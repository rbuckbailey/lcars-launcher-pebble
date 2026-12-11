// LCARS Console — PebbleKit JS bridge
// Handles Watch State plugin (watch/app discovery + launch_app / shortcuts),
// optional plugin actions, watch-side in-app assignment sync, live configPage
// messaging, and binary watch sync. Starts completely unassigned when fresh.

var WATCH_STATE_PLUGIN = '00000000-0000-0000-0001-000000000007';
var STORAGE_KEY = 'lcars_launcher_config_v2';
var ICONS_STORAGE_KEY = 'lcars_launcher_icons_v2';

var NUM_PROFILES = 9;
var NUM_SLOTS = 10;
var MAX_SUB_ITEMS = 3;
var MAX_CATALOG_APPS = 48;
var LABEL_MAX_LEN = 12;
var PROFILE_NAME_LEN = 12;
var SUB_IDX_DIRECT = 0xFF;

// Built-in target IDs matching BuiltinTarget enum in src/c/model.h
var BUILTIN_UUIDS = {
  1:  { uuid: '67a32d95-ef69-46d4-a0b9-854cc62f97f9', name: 'Alarms',              icon: 1,  color: 0, kind: 'system' },
  2:  { uuid: '61b22bc8-1e29-460d-a236-3fe409a439ff', name: 'Weather',             icon: 2,  color: 6, kind: 'system' },
  3:  { uuid: '36d8c6ed-4c83-4fa1-a9e2-8f12dc941f8c', name: 'Health',              icon: 3,  color: 2, kind: 'system' },
  4:  { uuid: 'fef82c82-7176-4e22-88de-35a3fc18d43f', name: 'Workout',             icon: 4,  color: 4, kind: 'system' },
  5:  { uuid: '1f03293d-47af-4f28-b960-f2b02a6dd757', name: 'Music',               icon: 5,  color: 5, kind: 'system' },
  6:  { uuid: 'b2cae818-10f8-46df-ad2b-98ad2254a3c1', name: 'Notifications',       icon: 6,  color: 3, kind: 'system' },
  7:  { uuid: '07e0d9cb-8957-4bf7-9d42-35bf47caadfe', name: 'Settings',            icon: 7,  color: 1, kind: 'system' },
  8:  { uuid: '18e443ce-38fd-47c8-84d5-6d0c775fbe55', name: 'Watchfaces',          icon: 19, color: 7, kind: 'system' },
  9:  { uuid: '79c76b48-6111-4e80-8deb-3119eebef33e', name: 'Timeline Future',     icon: 8,  color: 3, kind: 'shortcut' },
  10: { uuid: 'daae3686-bff6-4ba5-921b-262f847bb6e8', name: 'Timeline Past',       icon: 8,  color: 2, kind: 'shortcut' },
  11: { uuid: '2220d805-cf9a-4e12-92b9-5ca778aff6bb', name: 'Quiet Time',          icon: 9,  color: 2, kind: 'shortcut' },
  12: { uuid: '88c28c12-7f81-42db-aaa6-14ccef6f27e5', name: 'Airplane Mode',       icon: 10, color: 4, kind: 'shortcut' },
  13: { uuid: 'd0f12e6c-97eb-2287-a2f5-115dfaa1d168', name: 'Backlight',           icon: 11, color: 0, kind: 'shortcut' },
  14: { uuid: '5cc5a4e8-150d-4ec3-9afc-965e3fdec3c3', name: 'Touch Toggle',        icon: 18, color: 3, kind: 'shortcut' },
  15: { uuid: 'd9c0d758-54bd-45b1-99ac-2a3a889350c9', name: 'Clear Notifications', icon: 6,  color: 1, kind: 'shortcut' },
  16: { uuid: '__PREVIOUS__',                         name: 'Previous App',        icon: 17, color: 7, kind: 'action' },
  17: { uuid: '__EXIT__',                             name: 'Exit Console',        icon: 17, color: 7, kind: 'local' }
};

var lockerApps = [];
var pluginActions = [];
var appsSub = null;
var syncQueue = [];
var syncActive = false;

function log(msg) {
  console.log('[LCARS] ' + msg);
}

function emptyItem() {
  return {
    targetType: 'none', // 'none' | 'app' | 'shortcut' | 'previous' | 'exit' | 'plugin'
    uuid: '',
    pluginUuid: '',
    actionName: '',
    builtinTarget: 0,
    displayMode: 0,
    iconId: 0,
    colorId: 0,
    label: '',
    customLabel: false
  };
}

function emptySlot() {
  return {
    kind: 0, // 0 = unassigned, 1 = action, 2 = submenu
    header: emptyItem(),
    subs: [emptyItem(), emptyItem(), emptyItem()]
  };
}

function emptyConfig(preserveGlobals) {
  var names = [
    'LCARS 47', 'TAP UP', 'TAP DOWN', 'HOLD UP', 'HOLD SEL', 'HOLD DOWN', 'HOLD BACK',
    'UP+DOWN', 'BACK+UP'
  ];
  var profiles = [];
  for (var p = 0; p < NUM_PROFILES; p++) {
    var slots = [];
    for (var s = 0; s < NUM_SLOTS; s++) slots.push(emptySlot());
    profiles.push({ name: names[p], slots: slots });
  }
  return {
    globals: preserveGlobals || {
      perKeyMenus: true,
      backTimeoutSec: 10,
      doubleBackExit: true,
      comboWindowMs: 220,
      showUnassignedChords: false,
      alwaysAutoExit: false,
      enableBackChords: false
    },
    profiles: profiles
  };
}

function loadConfig() {
  try {
    var raw = localStorage.getItem(STORAGE_KEY);
    if (raw) {
      var parsed = JSON.parse(raw);
      if (parsed && parsed.globals && parsed.profiles && parsed.profiles.length > 0) {
        // Seamlessly upgrade older 7-profile / 7-slot configs
        var def = emptyConfig(parsed.globals);
        if (parsed.globals.enableBackChords === undefined) {
          parsed.globals.enableBackChords = false;
        }
        while (parsed.profiles.length < NUM_PROFILES) {
          parsed.profiles.push(def.profiles[parsed.profiles.length]);
        }
        for (var p = 0; p < parsed.profiles.length; p++) {
          if (!parsed.profiles[p].slots) parsed.profiles[p].slots = [];
          while (parsed.profiles[p].slots.length < NUM_SLOTS) {
            parsed.profiles[p].slots.push(emptySlot());
          }
        }
        return parsed;
      }
    }
  } catch (e) {
    log('loadConfig error: ' + e);
  }
  return emptyConfig();
}

function saveConfig(cfg) {
  try {
    localStorage.setItem(STORAGE_KEY, JSON.stringify(cfg));
  } catch (e) {
    log('saveConfig error: ' + e);
  }
}

function loadCustomIcons() {
  try {
    var raw = localStorage.getItem(ICONS_STORAGE_KEY);
    if (raw) return JSON.parse(raw) || {};
  } catch (e) {
    log('loadCustomIcons error: ' + e);
  }
  return {};
}

function saveCustomIcons(icons) {
  try {
    localStorage.setItem(ICONS_STORAGE_KEY, JSON.stringify(icons));
  } catch (e) {
    log('saveCustomIcons error: ' + e);
  }
}

// ---------------------------------------------------------------- Watch Sync

function encodeAscii(str, fixedLen) {
  var bytes = [];
  var s = (str || '').toString();
  for (var i = 0; i < fixedLen; i++) {
    if (i < fixedLen - 1 && i < s.length) {
      var code = s.charCodeAt(i);
      bytes.push(code >= 32 && code <= 126 ? code : 32);
    } else {
      bytes.push(0);
    }
  }
  return bytes;
}

function packItemBytes(item) {
  var it = item || emptyItem();
  var assigned = it.targetType && it.targetType !== 'none';
  var out = [
    (assigned ? (it.builtinTarget || 0) : 0) & 0xFF,
    (it.displayMode || 0) & 0xFF,
    (it.iconId || 0) & 0xFF,
    (it.colorId || 0) & 0xFF
  ];
  return out.concat(encodeAscii(assigned ? (it.label || '').toUpperCase() : '', LABEL_MAX_LEN));
}

function packHeaderBytes(item) {
  var it = item || emptyItem();
  var out = [
    (it.builtinTarget || 0) & 0xFF,
    (it.displayMode || 0) & 0xFF,
    (it.iconId || 0) & 0xFF,
    (it.colorId || 0) & 0xFF
  ];
  return out.concat(encodeAscii((it.label || '').toUpperCase(), LABEL_MAX_LEN));
}

function packSlotBytes(profileIdx, slotIdx, slot) {
  var sl = slot || emptySlot();
  var subCount = (sl.kind === 2) ? MAX_SUB_ITEMS : 0;
  var out = [
    profileIdx & 0xFF,
    slotIdx & 0xFF,
    (sl.kind || 0) & 0xFF,
    subCount & 0xFF
  ];
  out = out.concat(sl.kind === 2 ? packHeaderBytes(sl.header) : packItemBytes(sl.header));
  for (var j = 0; j < MAX_SUB_ITEMS; j++) {
    out = out.concat(packItemBytes((sl.subs && sl.subs[j]) || emptyItem()));
  }
  return out;
}

function packGlobalsBytes(g) {
  return [
    3, // version
    g.perKeyMenus ? 1 : 0,
    Math.max(0, Math.min(60, parseInt(g.backTimeoutSec, 10) || 0)),
    g.doubleBackExit ? 1 : 0,
    Math.max(8, Math.min(60, Math.round((parseInt(g.comboWindowMs, 10) || 220) / 10))),
    g.showUnassignedChords ? 1 : 0,
    g.alwaysAutoExit ? 1 : 0,
    g.enableBackChords ? 1 : 0
  ];
}

function enqueueMessage(payload, priority) {
  var item = { payload: payload, retries: 3 };
  if (priority) syncQueue.unshift(item);
  else syncQueue.push(item);
  if (!syncActive) drainSyncQueue();
}

function drainSyncQueue() {
  if (syncQueue.length === 0) {
    syncActive = false;
    return;
  }
  syncActive = true;
  var next = syncQueue.shift();
  Pebble.sendAppMessage(
    next.payload,
    function () {
      drainSyncQueue();
    },
    function (err) {
      log('AppMessage failed: ' + JSON.stringify(err));
      if (next.retries > 0) {
        next.retries--;
        syncQueue.unshift(next);
        setTimeout(drainSyncQueue, 180);
      } else {
        drainSyncQueue();
      }
    }
  );
}

function syncFullConfigToWatch(cfg, iconsMap, clearIcons) {
  syncQueue = [];
  enqueueMessage({ KEY_GLOBAL_CFG: packGlobalsBytes(cfg.globals) });
  enqueueMessage({ KEY_CLEAR_PROFILE: 0xFF });
  if (clearIcons) {
    enqueueMessage({ KEY_CLEAR_ICONS: 1 });
  }

  for (var p = 0; p < NUM_PROFILES; p++) {
    var prof = cfg.profiles[p];
    if (!prof) continue;
    var nameBytes = [p & 0xFF].concat(encodeAscii((prof.name || '').toUpperCase(), PROFILE_NAME_LEN - 1));
    enqueueMessage({ KEY_PROFILE_NAME: nameBytes });

    for (var s = 0; s < NUM_SLOTS; s++) {
      var sl = prof.slots[s];
      if (sl && sl.kind && sl.kind !== 0) {
        enqueueMessage({ KEY_SLOT_PACK: packSlotBytes(p, s, sl) });
      }
    }
  }

  if (iconsMap) {
    Object.keys(iconsMap).forEach(function (idxStr) {
      var idx = parseInt(idxStr, 10);
      var ic = iconsMap[idxStr];
      if (!ic || !ic.data || !ic.w || !ic.h) return;
      var meta = (idx & 0xFF) | ((ic.w & 0xFF) << 8) | ((ic.h & 0xFF) << 16) | ((ic.bpp & 0xFF) << 24);
      enqueueMessage({ KEY_ICON_META: meta, KEY_ICON_DATA: ic.data });
    });
  }

  enqueueMessage({ KEY_SYNC_DONE: 1 });
}

function syncCatalogToWatch() {
  var count = Math.min(lockerApps.length, MAX_CATALOG_APPS);
  enqueueMessage({ KEY_CATALOG_START: count });
  for (var i = 0; i < count; i++) {
    var a = lockerApps[i];
    var typeByte = a.type === 'watchface' ? 1 : 0;
    var nameBytes = [];
    var s = (a.name || '').slice(0, 17);
    for (var j = 0; j < s.length; j++) {
      var c = s.charCodeAt(j);
      nameBytes.push(c >= 32 && c <= 126 ? c : 32);
    }
    enqueueMessage({ KEY_CATALOG_ITEM: [i & 0xFF, typeByte].concat(nameBytes) });
  }
}

// ---------------------------------------------------------------- Launching

function invokeWatchStateLaunch(uuid) {
  if (typeof Pebble.invokeAction !== 'function') {
    log('Pebble.invokeAction unavailable on this host');
    return;
  }
  if (uuid === '__PREVIOUS__') {
    Pebble.invokeAction({
      plugin: WATCH_STATE_PLUGIN,
      action: 'launch_previous_app',
      args: {}
    }).then(function (res) {
      log('launch_previous_app: ' + JSON.stringify(res));
    });
    return;
  }
  Pebble.invokeAction({
    plugin: WATCH_STATE_PLUGIN,
    action: 'launch_app',
    args: { uuid: uuid }
  }).then(function (res) {
    log('launch_app(' + uuid + '): ' + JSON.stringify(res));
  });
}

function handleWatchTrigger(packed, builtinFallback) {
  var profileIdx = (packed >> 16) & 0xFF;
  var slotIdx = (packed >> 8) & 0xFF;
  var subIdx = packed & 0xFF;

  var cfg = loadConfig();
  var item = null;
  if (cfg.profiles[profileIdx] && cfg.profiles[profileIdx].slots[slotIdx]) {
    var sl = cfg.profiles[profileIdx].slots[slotIdx];
    if (subIdx === SUB_IDX_DIRECT) {
      item = sl.header;
    } else if (sl.subs && sl.subs[subIdx]) {
      item = sl.subs[subIdx];
    }
  }

  if (item && item.targetType && item.targetType !== 'none') {
    if (item.targetType === 'previous') {
      invokeWatchStateLaunch('__PREVIOUS__');
      return;
    }
    if (item.targetType === 'plugin' && item.pluginUuid && item.actionName) {
      if (typeof Pebble.invokeAction === 'function') {
        Pebble.invokeAction({
          plugin: item.pluginUuid,
          action: item.actionName,
          args: {}
        }).then(function (res) {
          log('plugin action ' + item.actionName + ': ' + JSON.stringify(res));
        });
      }
      return;
    }
    if (item.uuid) {
      invokeWatchStateLaunch(item.uuid);
      return;
    }
  }

  var info = BUILTIN_UUIDS[builtinFallback];
  if (info && info.uuid && info.uuid !== '__EXIT__') {
    invokeWatchStateLaunch(info.uuid);
  }
}

function handleWatchAssign(bytes) {
  if (!bytes || bytes.length < 6) return;
  var profileIdx = bytes[0];
  var slotIdx = bytes[1];
  var subIdx = bytes[2];
  var kind = bytes[3];
  var catalogIdx = bytes[4];
  var builtinTarget = bytes[5];

  if (profileIdx >= NUM_PROFILES || slotIdx >= NUM_SLOTS) return;

  var cfg = loadConfig();
  var slot = cfg.profiles[profileIdx].slots[slotIdx];
  var slotColors = [4, 0, 1, 2, 3, 5, 6];
  var pickedColor = subIdx === SUB_IDX_DIRECT
    ? slotColors[slotIdx % 7]
    : slotColors[(subIdx + 1) % 7];

  if (kind === 0) {
    if (subIdx === SUB_IDX_DIRECT) {
      cfg.profiles[profileIdx].slots[slotIdx] = emptySlot();
    } else if (subIdx < MAX_SUB_ITEMS && slot.subs) {
      slot.subs[subIdx] = emptyItem();
    }
  } else if (kind === 2 && subIdx === SUB_IDX_DIRECT) {
    slot.kind = 2;
    slot.header = emptyItem();
    slot.header.iconId = 15;
    slot.header.colorId = pickedColor;
    slot.header.label = 'SUBMENU';
    slot.subs = [emptyItem(), emptyItem(), emptyItem()];
  } else {
    var targetItem = emptyItem();
    if (catalogIdx !== 0xFF && lockerApps[catalogIdx]) {
      var app = lockerApps[catalogIdx];
      targetItem.targetType = 'app';
      targetItem.uuid = app.uuid;
      targetItem.builtinTarget = 0;
      targetItem.iconId = app.type === 'watchface' ? 19 : 0;
      targetItem.colorId = pickedColor;
      targetItem.label = (app.name || '').toUpperCase().slice(0, 11);
    } else if (builtinTarget > 0 && BUILTIN_UUIDS[builtinTarget]) {
      var b = BUILTIN_UUIDS[builtinTarget];
      targetItem.targetType = builtinTarget === 16 ? 'previous' :
        (builtinTarget === 17 ? 'exit' : (b.kind === 'shortcut' ? 'shortcut' : 'app'));
      targetItem.uuid = b.uuid;
      targetItem.builtinTarget = builtinTarget;
      targetItem.iconId = b.icon;
      targetItem.colorId = b.color;
      targetItem.label = b.name.toUpperCase().slice(0, 11);
    } else {
      return;
    }

    if (subIdx === SUB_IDX_DIRECT) {
      slot.kind = 1;
      slot.header = targetItem;
    } else if (subIdx < MAX_SUB_ITEMS) {
      slot.kind = 2;
      if (!slot.subs) slot.subs = [emptyItem(), emptyItem(), emptyItem()];
      slot.subs[subIdx] = targetItem;
    }
  }

  saveConfig(cfg);
  log('Recorded in-app assignment p=' + profileIdx + ' s=' + slotIdx + ' sub=' + subIdx);
  if (typeof Pebble.sendConfigMessage === 'function') {
    Pebble.sendConfigMessage({ type: 'configUpdated', config: cfg });
  }
}

// ---------------------------------------------------------------- Discovery

function discoverPlugins() {
  pluginActions = [];
  if (typeof Pebble.enumeratePlugins !== 'function') return;
  try {
    var list = Pebble.enumeratePlugins() || [];
    list.forEach(function (pl) {
      if (!pl || !pl.actions) return;
      pl.actions.forEach(function (act) {
        var req = (act.parameters && act.parameters.required) || [];
        if (req.length === 0 && pl.uuid !== WATCH_STATE_PLUGIN) {
          pluginActions.push({
            pluginUuid: pl.uuid,
            pluginName: pl.name || 'Plugin',
            actionName: act.name,
            description: act.description || act.name
          });
        }
      });
    });
  } catch (e) {
    log('enumeratePlugins error: ' + e);
  }
}

function subscribeLockerApps() {
  if (typeof Pebble.subscribeToSource !== 'function') {
    log('subscribeToSource unavailable; using system app list only');
    return;
  }
  if (appsSub) {
    try { appsSub.unsubscribe(); } catch (e) {}
  }
  appsSub = Pebble.subscribeToSource({
    category: 'watch',
    item: 'app',
    properties: ['name', 'type'],
    onData: function (env) {
      var instances = (env && env.instances) || [];
      lockerApps = instances.map(function (inst) {
        var p = inst.properties || {};
        return {
          uuid: inst.instanceId,
          name: (p.name && p.name.shortText && p.name.shortText.text) || inst.instanceId,
          type: (p.type && p.type.shortText && p.type.shortText.text) || 'watchapp'
        };
      });
      lockerApps.sort(function (a, b) {
        return a.name.toLowerCase().localeCompare(b.name.toLowerCase());
      });
      log('Discovered ' + lockerApps.length + ' locker app(s)');
      syncCatalogToWatch();
      if (typeof Pebble.sendConfigMessage === 'function') {
        Pebble.sendConfigMessage({ type: 'apps', lockerApps: lockerApps, pluginActions: pluginActions });
      }
    },
    onError: function (err) {
      log('watch/app error: ' + JSON.stringify(err));
    }
  });
}

// ---------------------------------------------------------------- Icon Fetch (PKJS)

var REBBLE_ALGOLIA_HOST = 'https://7683ow76eq-dsn.algolia.net/1/indexes/rebble-appstore-production/query';
var REBBLE_ALGOLIA_APP_ID = '7683OW76EQ';
var REBBLE_ALGOLIA_API_KEY = '252f4938082b8693a8a9fc0157d1d24f';

function arrayBufferToBase64(buf) {
  var bytes = new Uint8Array(buf);
  var chars = 'ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/';
  var out = '';
  for (var i = 0; i < bytes.length; i += 3) {
    var b0 = bytes[i];
    var b1 = (i + 1 < bytes.length) ? bytes[i + 1] : 0;
    var b2 = (i + 2 < bytes.length) ? bytes[i + 2] : 0;
    out += chars[b0 >> 2];
    out += chars[((b0 & 3) << 4) | (b1 >> 4)];
    out += (i + 1 < bytes.length) ? chars[((b1 & 15) << 2) | (b2 >> 6)] : '=';
    out += (i + 2 < bytes.length) ? chars[b2 & 63] : '=';
  }
  return out;
}

function extractImageUrl(field) {
  if (!field) return '';
  if (typeof field === 'string') return field;
  return field['48x48'] || field['28x28'] || field['80x80'] || field['144x144'] || '';
}

function queryInternetPerm(domain) {
  if (typeof Pebble !== 'undefined' && Pebble.permissions && typeof Pebble.permissions.query === 'function') {
    try {
      return Promise.resolve(Pebble.permissions.query('Internet/' + domain)).catch(function () {
        return 'unknown';
      });
    } catch (e) {
      return Promise.resolve('unknown');
    }
  }
  return Promise.resolve('unknown');
}

function combineStorePerm(p1, p2) {
  if (p1 === 'denied' || p2 === 'denied') return 'denied';
  if (p1 === 'granted' && p2 === 'granted') return 'granted';
  if (p1 === 'prompt' || p2 === 'prompt') return 'prompt';
  return 'unknown';
}

function xhrJson(method, url, headers, bodyObj, cb) {
  var xhr = new XMLHttpRequest();
  xhr.open(method, url, true);
  if (headers) {
    Object.keys(headers).forEach(function (k) {
      xhr.setRequestHeader(k, headers[k]);
    });
  }
  xhr.onload = function () {
    if (xhr.status >= 200 && xhr.status < 300) {
      try {
        cb(null, JSON.parse(xhr.responseText));
      } catch (err) {
        cb('Invalid JSON');
      }
    } else if (xhr.status === 404) {
      cb('Not found');
    } else {
      cb('HTTP ' + xhr.status);
    }
  };
  xhr.onerror = function () {
    cb('Blocked or offline');
  };
  try {
    xhr.send(bodyObj ? JSON.stringify(bodyObj) : null);
  } catch (err) {
    cb('Blocked: ' + err);
  }
}

function xhrGetBinaryDataUrl(url, cb) {
  var xhr = new XMLHttpRequest();
  xhr.open('GET', url, true);
  xhr.responseType = 'arraybuffer';
  xhr.onload = function () {
    if (xhr.status >= 200 && xhr.status < 300 && xhr.response) {
      var ct = (xhr.getResponseHeader && xhr.getResponseHeader('Content-Type')) || 'image/png';
      ct = ct.split(';')[0].trim() || 'image/png';
      cb(null, 'data:' + ct + ';base64,' + arrayBufferToBase64(xhr.response));
    } else {
      cb('Icon HTTP ' + xhr.status);
    }
  };
  xhr.onerror = function () {
    cb('Icon download blocked');
  };
  try {
    xhr.send();
  } catch (err) {
    cb('Icon fetch error: ' + err);
  }
}

function fetchFromPebbleStore(uuid, cb) {
  var apiUrl = 'https://appstore-api.repebble.com/api/v1/apps/uuid/' + encodeURIComponent(uuid);
  log('Checking Pebble store: ' + apiUrl);
  xhrJson('GET', apiUrl, null, null, function (err, json) {
    if (err) {
      cb({ ok: false, error: 'Pebble: ' + err });
      return;
    }
    var app = (json && json.data && json.data.length) ? json.data[0] : json;
    if (!app || app.error) {
      cb({ ok: false, error: 'Pebble: Not found' });
      return;
    }
    var iconUrl = extractImageUrl(app.icon_image) || extractImageUrl(app.list_image);
    if (!iconUrl) {
      cb({ ok: false, error: 'Pebble: No icon asset' });
      return;
    }
    log('Downloading Pebble icon: ' + iconUrl);
    xhrGetBinaryDataUrl(iconUrl, function (imgErr, dataUrl) {
      if (imgErr || !dataUrl) {
        cb({ ok: false, error: 'Pebble: ' + (imgErr || 'Empty icon') });
        return;
      }
      cb({
        ok: true,
        source: 'Pebble',
        title: app.title || '',
        tintable: !!app.icon_tintable,
        dataUrl: dataUrl
      });
    });
  });
}

function rebbleAlgoliaQuery(queryText, cb) {
  xhrJson(
    'POST',
    REBBLE_ALGOLIA_HOST,
    {
      'X-Algolia-Application-Id': REBBLE_ALGOLIA_APP_ID,
      'X-Algolia-API-Key': REBBLE_ALGOLIA_API_KEY,
      'Content-Type': 'application/json'
    },
    { query: queryText, hitsPerPage: 8 },
    cb
  );
}

function fetchRebbleHitIcon(hit, cb) {
  var iconUrl = extractImageUrl(hit.icon_image) || extractImageUrl(hit.list_image);
  if (iconUrl) {
    log('Downloading Rebble icon: ' + iconUrl);
    xhrGetBinaryDataUrl(iconUrl, function (imgErr, dataUrl) {
      if (imgErr || !dataUrl) {
        cb({ ok: false, error: 'Rebble: ' + (imgErr || 'Empty icon') });
        return;
      }
      cb({
        ok: true,
        source: 'Rebble',
        title: hit.title || '',
        tintable: false,
        dataUrl: dataUrl
      });
    });
    return;
  }
  if (!hit.id) {
    cb({ ok: false, error: 'Rebble: No icon asset' });
    return;
  }
  var detailUrl = 'https://appstore-api.rebble.io/api/v1/apps/id/' + encodeURIComponent(hit.id);
  xhrJson('GET', detailUrl, null, null, function (err, json) {
    if (err) {
      cb({ ok: false, error: 'Rebble: ' + err });
      return;
    }
    var app = (json && json.data && json.data.length) ? json.data[0] : json;
    var url2 = app ? (extractImageUrl(app.icon_image) || extractImageUrl(app.list_image)) : '';
    if (!url2) {
      cb({ ok: false, error: 'Rebble: No icon asset' });
      return;
    }
    xhrGetBinaryDataUrl(url2, function (imgErr, dataUrl) {
      if (imgErr || !dataUrl) {
        cb({ ok: false, error: 'Rebble: ' + (imgErr || 'Empty icon') });
        return;
      }
      cb({
        ok: true,
        source: 'Rebble',
        title: (app && app.title) || hit.title || '',
        tintable: false,
        dataUrl: dataUrl
      });
    });
  });
}

function fetchFromRebbleStore(uuid, appName, cb) {
  log('Checking Rebble store for UUID: ' + uuid);
  rebbleAlgoliaQuery(uuid, function (err, json) {
    if (err) {
      cb({ ok: false, error: 'Rebble: ' + err });
      return;
    }
    var hits = (json && json.hits) || [];
    var match = null;
    for (var i = 0; i < hits.length; i++) {
      if (hits[i] && hits[i].uuid && hits[i].uuid.toLowerCase() === uuid) {
        match = hits[i];
        break;
      }
    }
    if (match) {
      fetchRebbleHitIcon(match, cb);
      return;
    }
    if (!appName) {
      cb({ ok: false, error: 'Rebble: Not found' });
      return;
    }
    // Secondary fallback: query by app title and verify exact UUID match
    rebbleAlgoliaQuery(appName, function (err2, json2) {
      if (err2) {
        cb({ ok: false, error: 'Rebble: Not found' });
        return;
      }
      var hits2 = (json2 && json2.hits) || [];
      for (var j = 0; j < hits2.length; j++) {
        if (hits2[j] && hits2[j].uuid && hits2[j].uuid.toLowerCase() === uuid) {
          fetchRebbleHitIcon(hits2[j], cb);
          return;
        }
      }
      cb({ ok: false, error: 'Rebble: Not found' });
    });
  });
}

function fetchStoreIconForUuid(uuid, appName, cb) {
  var clean = (uuid || '').trim().toLowerCase();
  if (!clean) {
    cb({ ok: false, error: 'Missing UUID' });
    return;
  }

  Promise.all([
    queryInternetPerm('appstore-api.repebble.com'),
    queryInternetPerm('assets.repebble.com'),
    queryInternetPerm('7683ow76eq-dsn.algolia.net'),
    queryInternetPerm('assets2.rebble.io')
  ]).then(function (perms) {
    var pebblePerm = combineStorePerm(perms[0], perms[1]);
    var rebblePerm = combineStorePerm(perms[2], perms[3]);

    // Build ordered list of stores to try:
    // - Never attempt a store whose permission is explicitly denied
    // - Prefer already-granted stores first
    var queue = [];
    if (rebblePerm === 'granted' && pebblePerm !== 'granted') {
      queue.push('rebble');
      if (pebblePerm !== 'denied') queue.push('pebble');
    } else {
      if (pebblePerm !== 'denied') queue.push('pebble');
      if (rebblePerm !== 'denied') queue.push('rebble');
    }

    if (queue.length === 0) {
      cb({ ok: false, error: 'Store Internet permissions denied (allow Pebble or Rebble in app settings)' });
      return;
    }

    var errors = [];
    function tryNext(idx) {
      if (idx >= queue.length) {
        cb({ ok: false, error: errors.join(' · ') || 'Not found in stores' });
        return;
      }
      var store = queue[idx];
      var handler = function (res) {
        if (res && res.ok) {
          cb(res);
          return;
        }
        if (res && res.error) errors.push(res.error);
        tryNext(idx + 1);
      };
      if (store === 'pebble') fetchFromPebbleStore(clean, handler);
      else fetchFromRebbleStore(clean, appName, handler);
    }
    tryNext(0);
  });
}

// ---------------------------------------------------------------- Lifecycle

Pebble.addEventListener('ready', function () {
  log('PKJS ready');
  discoverPlugins();
  subscribeLockerApps();
});

Pebble.addEventListener('appmessage', function (e) {
  var payload = e.payload || {};
  if (payload.KEY_TRIGGER_ACTION !== undefined) {
    handleWatchTrigger(payload.KEY_TRIGGER_ACTION, payload.KEY_TRIGGER_BUILTIN || 0);
  }
  if (payload.KEY_WATCH_ASSIGN !== undefined) {
    handleWatchAssign(payload.KEY_WATCH_ASSIGN);
  }
});

function notifyWatchSettingsOpen(isOpen) {
  enqueueMessage({ KEY_SETTINGS_OPEN: isOpen ? 1 : 0 }, isOpen);
}

Pebble.addEventListener('configmessage', function (e) {
  var msg = e.data || {};
  switch (msg.type) {
    case 'init': {
      notifyWatchSettingsOpen(true);
      discoverPlugins();
      e.respond({
        config: loadConfig(),
        customIcons: loadCustomIcons(),
        lockerApps: lockerApps,
        builtinTargets: BUILTIN_UUIDS,
        pluginActions: pluginActions
      });
      return;
    }
    case 'settingsPing': {
      notifyWatchSettingsOpen(true);
      e.respond({ ok: true });
      return;
    }
    case 'settingsClosed': {
      notifyWatchSettingsOpen(false);
      e.respond({ ok: true });
      return;
    }
    case 'saveConfig': {
      if (msg.config) {
        saveConfig(msg.config);
        if (msg.customIcons) saveCustomIcons(msg.customIcons);
        syncFullConfigToWatch(msg.config, msg.customIcons || loadCustomIcons(), false);
        notifyWatchSettingsOpen(true);
      }
      e.respond({ ok: true });
      return;
    }
    case 'fetchAppIcon': {
      notifyWatchSettingsOpen(true);
      fetchStoreIconForUuid(msg.uuid, msg.appName || '', function (result) {
        e.respond(result);
      });
      return;
    }
    case 'clearAll': {
      var prev = loadConfig();
      var cleared = emptyConfig(prev.globals);
      saveConfig(cleared);
      saveCustomIcons({});
      syncFullConfigToWatch(cleared, {}, true);
      notifyWatchSettingsOpen(true);
      e.respond({ ok: true, config: cleared, customIcons: {} });
      return;
    }
    default:
      e.respond({ error: 'unknown message type' });
  }
});
