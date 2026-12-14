
// CF fork: the CF Integrations tab (Apps section), the same settings as Settings > CF Integrations
// on the TV. Reads GET /api/cf and changes a setting with POST /api/cf/set {key, value}.
let cfStatus = null;
let cfView = 'ring';

const CF_APP_NAMES = {};

function cfText(id, text) {
  const el = q(id);
  if (el) el.textContent = text;
}

function cfShowView(view) {
  cfView = view;
  document.querySelectorAll('#cfpane [data-cf-view]').forEach(b => {
    const sel = b.dataset.cfView === view;
    b.setAttribute('aria-selected', sel ? 'true' : 'false');
    b.style.color = sel ? '#38d39a' : '';
    b.style.boxShadow = sel ? 'inset 0 -3px 0 #38d39a' : '';
  });
  document.querySelectorAll('#cfpane [data-cf-panel]').forEach(p => {
    p.hidden = p.dataset.cfPanel !== view;
  });
}

function cfRender(st) {
  cfStatus = st;
  const ring = (st && st.ring) || {};
  const on = ring.popupEnabled !== false;
  const sw = q('cf-ring-switch');
  if (sw) {
    sw.textContent = on ? t('common.on', 'On') : t('common.off', 'Off');
    sw.className = 'pill ' + (on ? 'on' : 'idle');
    sw.setAttribute('aria-pressed', on ? 'true' : 'false');
  }
  cfText('cf-ring-size', 'Large  ' + (ring.popupWidth || 768) + ' × ' + (ring.popupHeight || 432));
  const corner = q('cf-ring-corner');
  if (corner) corner.value = ring.corner || 'bottom-right';
  const deb = q('cf-ring-debounce');
  if (deb) deb.value = String(ring.debounceSeconds || 30);
  const relay = ring.relay && ring.relay.running;
  cfText('cf-ring-relay', relay ? t('cf.running', 'Running') : t('cf.notAnswering', 'Not answering'));
  const list = q('cf-buttons');
  if (list) {
    list.textContent = '';
    (st.buttons || []).forEach(b => {
      const rowEl = document.createElement('div');
      rowEl.className = 'prot-row';
      const main = document.createElement('div');
      main.className = 'prot-main';
      const title = document.createElement('div');
      title.className = 'prot-title';
      title.textContent = t('cf.buttonName', '{name} button').replace('{name}', b.button);
      main.appendChild(title);
      const status = document.createElement('div');
      status.className = 'prot-status';
      status.textContent = (b.targetName || 'Nothing') + '  ·  ' + b.via;
      rowEl.appendChild(main);
      rowEl.appendChild(status);
      list.appendChild(rowEl);
    });
  }
}

async function loadCf() {
  try {
    const r = await (await fetch(api('/api/cf'))).json();
    if (!r || r.ok === false) throw new Error((r && r.error) || 'unknown error');
    cfRender(r);
    cfText('cf-note', '');
  } catch (e) {
    cfText('cf-note', t('cf.couldNotLoad', 'Could not load CF Integrations:') + ' ' + e.message);
  }
  cfShowView(cfView);
}

async function cfSet(key, value) {
  try {
    const res = await fetch(api('/api/cf/set'), {
      method: 'POST',
      headers: { 'Content-Type': 'application/json' },
      body: JSON.stringify({ key: key, value: value })
    });
    const r = await res.json();
    if (!r || !r.ok) throw new Error((r && r.error) || 'unknown error');
    cfRender(r);
    cfText('cf-note', t('cf.saved', 'Saved.'));
  } catch (e) {
    cfText('cf-note', t('cf.couldNotSave', 'Could not save:') + ' ' + e.message);
    loadCf();
  }
}

function cfToggleRing() {
  const on = !(cfStatus && cfStatus.ring && cfStatus.ring.popupEnabled === false);
  cfSet('ring.popupEnabled', !on);
}

function cfDebounceChanged(sel) {
  cfSet('ring.debounceSeconds', Number(sel.value));
}

function cfCornerChanged(sel) {
  cfSet('ring.corner', sel.value);
}
