"""Mock the radio and serial driver: these tests do not access any physical device."""
import asyncio
from contextlib import asynccontextmanager
from pathlib import Path
import sys
from threading import Event
from types import SimpleNamespace
import unittest
from unittest.mock import MagicMock, patch

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'bridge'))
from ble_transport import Fallback, check_address
import bridge

ADDRESS = 'AA:BB:CC:11:22:33'


class WirelessTests(unittest.TestCase):
    def test_address_required(self):
        for bad in ('', None, 'StackChan Status', 'AA:BB:CC:11:22:33:44'):
            with self.assertRaises(ValueError):
                check_address(bad)
        self.assertEqual(check_address(ADDRESS.lower()), ADDRESS)

    def test_reconnect_only_sends_latest_and_usb_cancels(self):
        writes, attempts = [], []
        connecting, release, sent, closed = Event(), Event(), Event(), Event()

        @asynccontextmanager
        async def connect(address):
            attempts.append(address)
            if len(attempts) == 2:
                connecting.set()
                while not release.is_set():
                    await asyncio.sleep(.005)
            async def send(frame):
                if len(attempts) == 1:
                    raise OSError('link dropped')
                writes.append(frame)
                sent.set()
            try:
                yield send
            finally:
                if len(attempts) == 2:
                    closed.set()

        link = Fallback(ADDRESS, connect, .01)
        self.assertIsNone(link.thread)
        try:
            link.write(b'SC 1\n')
            self.assertTrue(connecting.wait(2))
            link.write(b'SC 6 CODEX WAITING\n')
            link.write(b'SC 4 CODEX CODING\n')
            # Wait until the event loop has received both updates before releasing the fake radio.
            link.loop.call_soon_threadsafe(release.set)
            self.assertTrue(sent.wait(2))
            self.assertEqual(writes, [b'SC 4 CODEX CODING\n'])
            link.pause()
            self.assertTrue(closed.wait(2))
            sent.clear()
            link.write(b'SC 2 read_file\n')
            self.assertTrue(sent.wait(2))
            self.assertEqual(writes[-1], b'SC 2 read_file\n')
        finally:
            link.close()
        self.assertFalse(link.thread.is_alive())
        self.assertEqual(attempts, [ADDRESS]*3)

    def test_exit_during_connection(self):
        started, stopped = Event(), Event()
        @asynccontextmanager
        async def stalled(address):
            started.set()
            try:
                await asyncio.sleep(60)
                yield None
            finally:
                stopped.set()
        link = Fallback(ADDRESS, stalled)
        link.write(b'SC 0\n')
        self.assertTrue(started.wait(2))
        link.close()
        self.assertTrue(stopped.is_set())
        self.assertFalse(link.thread.is_alive())

    def test_real_bridge_auto_routing_with_fake_serial(self):
        # Run a private local listener, never the live bridge or a real COM port.
        frames = iter(['reading', 'coding', 'running', None])
        def active(sessions):
            phase = next(frames)
            if phase:
                sessions.update('dsh', 'test', phase)
            return bool(phase)
        first, second = MagicMock(), MagicMock()
        first.write.side_effect = [None, OSError('unplugged')]
        fake_serial = SimpleNamespace(Serial=MagicMock(side_effect=[first, second]), SerialException=OSError)
        with patch.dict(sys.modules, serial=fake_serial), patch('display.Titles', return_value=None), \
             patch('bridge.pump'), patch('ble_transport.Fallback') as ble:
            bridge.run('TEST', False, bridge_port=0, lifetime=SimpleNamespace(active=active), ble_address=ADDRESS)
        self.assertEqual(first.write.call_args_list[0].args[0], b'SC 2\n')
        ble.return_value.write.assert_called_once_with(b'SC 4\n')
        second.write.assert_called_once_with(b'SC 5\n')
        self.assertEqual(ble.return_value.pause.call_count, 2)
        ble.return_value.close.assert_called_once()
        first.close.assert_called_once()
        second.close.assert_called_once()


if __name__ == '__main__':
    unittest.main()
