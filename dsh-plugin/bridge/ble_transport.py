"""Optional Windows BLE fallback. No radio, scanning or worker on the normal USB path."""
import asyncio
from contextlib import asynccontextmanager
from pathlib import Path
import re
import sys
from threading import Thread

SERVICE = '65bb87ea-4b95-4d28-a282-b7205fd10ca0'
RX = '65bb87ea-4b95-4d28-a282-b7205fd10ca1'


def check_address(address):
    if not isinstance(address, str) or not re.fullmatch(r'(?:[0-9a-fA-F]{2}:){5}[0-9a-fA-F]{2}', address):
        raise ValueError('Expected the Bluetooth address on the StackChan dashboard (AA:BB:CC:DD:EE:FF)')
    return address.upper()


@asynccontextmanager
async def connect_paired(address):
    # Look up exactly one paired peripheral, not the first device with a matching name.
    from bleak import BleakClient, BleakScanner
    from bleak.backends.device import BLEDevice
    from winrt.windows.devices.bluetooth import BluetoothLEDevice
    async with asyncio.timeout(5):
        peer = await BluetoothLEDevice.from_bluetooth_address_async(int(address.replace(':', ''), 16))
    if peer is None:
        raise OSError('BLE device unavailable')
    try:
        if not peer.device_information.pairing.is_paired:
            raise OSError('Pair StackChan Status in Windows Bluetooth settings first')
        name = peer.name
    finally:
        # Release the pairing check before Bleak opens its own WinRT device handle.
        peer.close()
    # Refresh the Windows device cache after a disconnect. A device still connected
    # to Windows may not advertise; in that case use only the verified address.
    device = await BleakScanner.find_device_by_address(address, timeout=2, service_uuids=[SERVICE])
    if device is None:
        device = BLEDevice(address, name, None)
    # Some Windows adapters reject UUID-filtered service discovery. Validate
    # both UUIDs after enumeration instead, before sending any status bytes.
    async with BleakClient(device, timeout=10, pair=False) as client:
        service = client.services.get_service(SERVICE)
        rx = service.get_characteristic(RX) if service else None
        if not rx or 'write' not in rx.properties:
            raise OSError('StackChan status service not found')
        async def send(frame):
            await client.write_gatt_char(rx, frame, response=True)
        yield send


class Fallback:
    """One latest-value mailbox, owned by the BLE loop. Never block USB on WinRT."""
    def __init__(self, address, connect=connect_paired, retry=2):
        self.address = check_address(address)
        self.connect, self.retry = connect, retry
        self.thread = self.task = self.frame = None
        self.active = False

    def write(self, frame):
        if self.thread is None:
            for root in Path(__file__).resolve().parents[1:3]:
                deps = root / '.build' / 'ble-python'
                if (deps / 'bleak').is_dir():
                    sys.path.insert(0, str(deps))
                    break
            self.loop = asyncio.new_event_loop()
            self.changed = asyncio.Event()
            self.thread = Thread(target=self._run, name='StackChan-BLE', daemon=True)
            self.thread.start()
        self.active = True
        self.loop.call_soon_threadsafe(self._publish, frame)

    def pause(self):
        if self.active:
            self.active = False
            self.loop.call_soon_threadsafe(self._publish, None)

    def close(self):
        if self.thread is not None:
            self.loop.call_soon_threadsafe(self.loop.stop)
            self.thread.join(3)

    def _run(self):
        asyncio.set_event_loop(self.loop)
        try:
            self.loop.run_forever()
        finally:
            self.frame = None  # cancellation during shutdown must not spawn another client
            pending = asyncio.all_tasks(self.loop)
            for task in pending:
                task.cancel()
            self.loop.run_until_complete(asyncio.gather(*pending, return_exceptions=True))
            self.loop.run_until_complete(self.loop.shutdown_asyncgens())
            self.loop.close()

    def _publish(self, frame):
        self.frame = frame
        if frame is None:
            if self.task and not self.task.done():
                self.task.cancel()
            return
        self.changed.set()
        if not self.task or self.task.done():
            self.task = self.loop.create_task(self._send())
            self.task.add_done_callback(self._finished)

    def _finished(self, task):
        # USB can drop again before cancellation finishes closing the old client.
        if self.task is task and self.frame is not None and task.cancelled():
            self._publish(self.frame)

    async def _send(self):
        previous_error = None
        while self.frame is not None:
            try:
                async with self.connect(self.address) as send:
                    first = True
                    while self.frame is not None:
                        self.changed.clear()
                        async with asyncio.timeout(3):
                            await send(self.frame)
                        if first:
                            print('BLE status write acknowledged', flush=True)
                            first = False
                            previous_error = None
                        await self.changed.wait()
            except Exception as exc:
                # WinRT and Bleak raise several unrelated exceptions. Do not log frame contents.
                error = type(exc).__name__
                if error != previous_error:
                    print(f'BLE unavailable ({error}); retrying', flush=True)
                    previous_error = error
                await asyncio.sleep(self.retry)
