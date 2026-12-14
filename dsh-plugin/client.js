// Settings page for the StackChan desk indicator. The host half exposes same-origin
// /stackchan/* routes; this page is the only UI and never touches the serial port.
window.__ModuleLoader__.load({
  id: 'stackchan-status',
  factory(require) {
    const React = require('react');
    const h = React.createElement;
    const language = globalThis.document?.documentElement?.lang || globalThis.navigator?.language || 'zh';
    const isEnglish = /^en(?:-|$)/i.test(language);
    const text = (zh, en) => isEnglish ? en : zh;

    const LABEL = { opacity: 0.75, fontSize: 13, marginRight: 10 };
    const ROW = { display: 'flex', alignItems: 'center', gap: 8, padding: '8px 0' };
    const FIELD = {
      background: 'rgba(127,127,127,0.14)',
      border: '1px solid rgba(127,127,127,0.32)',
      borderRadius: 8,
      color: 'inherit',
      fontSize: 13,
      padding: '6px 10px',
      minWidth: 150,
    };
    const BUTTON = {
      ...FIELD,
      cursor: 'pointer',
      minWidth: 96,
      textAlign: 'center',
    };

    function api(path, body) {
      const init = body
        ? { method: 'POST', headers: { 'Content-Type': 'application/json' }, body: JSON.stringify(body) }
        : undefined;
      return fetch(path, init).then(response => {
        if (!response.ok) throw new Error(`HTTP ${response.status}`);
        return response.json();
      });
    }

    function Section() {
      const [config, setConfig] = React.useState(null);
      const [ports, setPorts] = React.useState([]);
      const [bridge, setBridge] = React.useState(false);
      const [note, setNote] = React.useState(text('正在读取设置…', 'Loading settings…'));
      const [busy, setBusy] = React.useState(false);

      const load = React.useCallback(() => {
        api('/stackchan/config')
          .then(data => {
            setConfig(data.config);
            setPorts(data.ports);
            setBridge(data.bridge);
            setNote(data.bridge ? text('桥接程序可访问', 'Bridge reachable') : text('无法连接到桥接程序', 'Bridge unavailable'));
          })
          .catch(error => setNote(text('读取设置失败：', 'Could not load settings: ') + error.message));
      }, []);
      React.useEffect(() => { load(); }, [load]);

      const change = (key, value) => setConfig(current => ({ ...current, [key]: value }));

      const run = action => {
        setBusy(true);
        action()
          .then(load)
          .catch(error => setNote(text('操作失败：', 'Action failed: ') + error.message))
          .finally(() => setBusy(false));
      };

      if (!config) return h('div', { style: { fontSize: 13, opacity: 0.8 } }, note || text('正在读取设置…', 'Loading settings…'));

      return h('div', { style: { display: 'flex', flexDirection: 'column', gap: 4, maxWidth: 640 } },
        h('div', { style: { fontSize: 15, fontWeight: 600, marginBottom: 6 } }, 'StackChan Status'),
        h('div', { style: { fontSize: 12, opacity: 0.6, marginBottom: 10 } },
          text('通过 USB 或蓝牙（BLE）显示 DSH 的工作状态。请在 stackchan-status.json 中设置连接模式和蓝牙地址。', 'Display DSH activity over USB or Bluetooth LE. Set the connection mode and Bluetooth address in stackchan-status.json.')),

        h('div', { style: ROW },
          h('span', { style: LABEL }, text('USB 串口', 'USB serial port')),
          h('select', {
            value: config.comPort,
            style: FIELD,
            onChange: event => change('comPort', event.target.value),
          }, (ports.length ? ports : [config.comPort]).map(port =>
            h('option', { key: port, value: port }, port))),
          h('button', {
            style: BUTTON,
            disabled: busy,
            onClick: () => run(async () => {
              const data = await api('/stackchan/config');
              setPorts(data.ports);
              setNote(data.ports.length ? text('已检测到串口：', 'Ports found: ') + data.ports.join(' / ') : text('未检测到可用串口', 'No serial ports detected'));
            }),
          }, text('检测串口', 'Scan ports'))),

        h('div', { style: ROW },
          h('span', { style: LABEL }, text('桥接端口', 'Bridge port')),
          h('input', {
            value: String(config.bridgePort),
            style: { ...FIELD, minWidth: 90 },
            onChange: event => change('bridgePort', Number(event.target.value) || 0),
          })),
        h('div', { style: ROW },
          h('span', { style: LABEL }, text('Python 路径', 'Python path')),
          h('input', {
            value: config.pythonPath ?? '',
            placeholder: text('请输入 python.exe 的完整路径', 'Full path to python.exe'),
            style: { ...FIELD, flex: 1 },
            onChange: event => change('pythonPath', event.target.value),
          })),
        h('div', { style: ROW },
          h('label', { style: { ...ROW, padding: 0, cursor: 'pointer' } },
            h('input', {
              type: 'checkbox',
              checked: !!config.autoStartBridge,
              onChange: event => change('autoStartBridge', event.target.checked),
            }),
            h('span', { style: { ...LABEL, marginRight: 0 } }, text('启动 DSH 时自动启动桥接程序', 'Start the bridge with DSH')))),
        h('div', { style: { ...ROW, marginTop: 6 } },
          h('button', {
            style: BUTTON,
            disabled: busy,
            onClick: () => run(() => api('/stackchan/save', config)),
          }, text('保存并重启桥接', 'Save and restart bridge')),
          h('button', {
            style: BUTTON,
            disabled: busy,
            onClick: () => run(() => api('/stackchan/restart', {})),
          }, text('重启桥接', 'Restart bridge')),
          h('button', {
            style: BUTTON,
            disabled: busy,
            onClick: () => run(() => api('/stackchan/selftest', {})),
          }, text('运行自检', 'Run self-test'))),
        h('div', { style: { fontSize: 12, opacity: 0.7, marginTop: 8 } },
          `${note}${bridge ? '' : text('（无法发送状态）', ' (cannot send updates)')}`));
    }

    return {
      inject: ['slots'],
      apply(ctx) {
        ctx.slots.inject('settings.section', function* () {
          yield ctx.slots.register({
            name: 'settings.section',
            id: 'stackchan-config',
            order: 40,
            label: () => 'StackChan Status',
          }, Section);
        });
      },
    };
  },
});
