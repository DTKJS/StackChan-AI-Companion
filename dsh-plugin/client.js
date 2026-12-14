// Settings page for the StackChan desk indicator. The host half exposes same-origin
// /stackchan/* routes; this page is the only UI and never touches the serial port.
window.__ModuleLoader__.load({
  id: 'stackchan-status',
  factory(require) {
    const React = require('react');
    const h = React.createElement;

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
      const [note, setNote] = React.useState('读取中…');
      const [busy, setBusy] = React.useState(false);

      const load = React.useCallback(() => {
        api('/stackchan/config')
          .then(data => {
            setConfig(data.config);
            setPorts(data.ports);
            setBridge(data.bridge);
            setNote(data.bridge ? '桥接在线' : '桥接离线');
          })
          .catch(error => setNote(`读取失败：${error.message}`));
      }, []);
      React.useEffect(() => { load(); }, [load]);

      const change = (key, value) => setConfig(current => ({ ...current, [key]: value }));

      const run = action => {
        setBusy(true);
        action()
          .then(load)
          .catch(error => setNote(`操作失败：${error.message}`))
          .finally(() => setBusy(false));
      };

      if (!config) return h('div', { style: { fontSize: 13, opacity: 0.8 } }, note || '读取中…');

      return h('div', { style: { display: 'flex', flexDirection: 'column', gap: 4, maxWidth: 640 } },
        h('div', { style: { fontSize: 15, fontWeight: 600, marginBottom: 6 } }, 'StackChan Status'),
        h('div', { style: { fontSize: 12, opacity: 0.6, marginBottom: 10 } },
          'USB 小机器人状态显示：开机自动拉起桥接，会话状态实时投到屏幕上。'),

        h('div', { style: ROW },
          h('span', { style: LABEL }, '串口'),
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
              setNote(data.ports.length ? `检测到 ${data.ports.join(' / ')}` : '没有检测到串口');
            }),
          }, '检测串口')),

        h('div', { style: ROW },
          h('span', { style: LABEL }, '桥接端口'),
          h('input', {
            value: String(config.bridgePort),
            style: { ...FIELD, minWidth: 90 },
            onChange: event => change('bridgePort', Number(event.target.value) || 0),
          })),
        h('div', { style: ROW },
          h('span', { style: LABEL }, 'Python 路径'),
          h('input', {
            value: config.pythonPath ?? '',
            placeholder: '留空 = 内置 Codex 运行时',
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
            h('span', { style: { ...LABEL, marginRight: 0 } }, '随 DSH 启动而启动'))),
        h('div', { style: { ...ROW, marginTop: 6 } },
          h('button', {
            style: BUTTON,
            disabled: busy,
            onClick: () => run(() => api('/stackchan/save', config)),
          }, '保存并重启桥接'),
          h('button', {
            style: BUTTON,
            disabled: busy,
            onClick: () => run(() => api('/stackchan/restart', {})),
          }, '重启桥接'),
          h('button', {
            style: BUTTON,
            disabled: busy,
            onClick: () => run(() => api('/stackchan/selftest', {})),
          }, '跑一遍自检')),
        h('div', { style: { fontSize: 12, opacity: 0.7, marginTop: 8 } },
          `${note}${bridge ? '' : '（设备不会亮灯）'}`));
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
