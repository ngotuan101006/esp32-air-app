#pragma once
#include <Arduino.h>

const char INDEX_HTML[] PROGMEM = R"rawliteral(
<!DOCTYPE html>
<html lang="vi">
<head>
<meta charset="UTF-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>Trạm quan trắc không khí</title>
<style>
:root{--bg:#eef3f6;--card:#fff;--line:#dbe4ea;--text:#10222e;--muted:#5b7080;--ai:#059669;--epa:#d97706;--raw:#e11d48;--tone:#94a3b8}
@media (prefers-color-scheme:dark){:root:not([data-theme="light"]){--bg:#0d1822;--card:#142433;--line:#233748;--text:#eaf2f7;--muted:#93a9b9;--ai:#34d399;--epa:#fbbf24;--raw:#fb7185;color-scheme:dark}}
:root[data-theme="dark"]{--bg:#0d1822;--card:#142433;--line:#233748;--text:#eaf2f7;--muted:#93a9b9;--ai:#34d399;--epa:#fbbf24;--raw:#fb7185;color-scheme:dark}
*{box-sizing:border-box;margin:0;padding:0}
body{font-family:system-ui,'Segoe UI',sans-serif;background:var(--bg);color:var(--text);padding:20px 14px;line-height:1.5}
.wrap{max-width:900px;margin:auto;display:grid;gap:14px}
header{display:flex;justify-content:space-between;align-items:flex-start;flex-wrap:wrap;gap:10px}
h1{font-size:1.35rem}
.muted{color:var(--muted);font-size:.85rem}
.warn{color:#d97706;font-weight:600}
.controls{display:flex;gap:6px;flex-wrap:wrap;align-items:center;justify-content:flex-end}
.btn{background:var(--card);color:var(--text);border:1px solid var(--line);border-radius:8px;padding:5px 10px;font-size:.8rem;font-weight:600;cursor:pointer}
.btn:hover{border-color:var(--muted)}
.panel{background:var(--card);border:1px solid var(--line);border-radius:16px;padding:20px;min-width:0}
.hero{border-top:6px solid var(--tone)}
.top{display:flex;align-items:center;gap:20px;flex-wrap:wrap}
#aqi{font-size:5.5rem;font-weight:800;line-height:1;font-variant-numeric:tabular-nums}
#status-text{font-size:1.5rem;font-weight:700}
.scale{position:relative;display:grid;grid-template-columns:50fr 50fr 50fr 50fr 100fr 200fr;height:10px;margin:20px 0 6px;gap:2px}
.scale i:nth-child(1){background:#22c55e;border-radius:9px 0 0 9px}
.scale i:nth-child(2){background:#facc15}
.scale i:nth-child(3){background:#f97316}
.scale i:nth-child(4){background:#ef4444}
.scale i:nth-child(5){background:#a855f7}
.scale i:nth-child(6){background:#7f1d1d;border-radius:0 9px 9px 0}
#pin{position:absolute;top:-5px;left:0;width:6px;height:20px;margin-left:-3px;background:var(--text);border:1px solid var(--card);border-radius:3px;transition:left .6s}
.row{display:grid;grid-template-columns:repeat(3,1fr);gap:14px}
.row .panel{padding:14px}
.num{font-size:1.8rem;font-weight:700;font-variant-numeric:tabular-nums;white-space:nowrap}
.num small{font-size:.8rem;font-weight:400;color:var(--muted);margin-left:3px}
.ai{color:var(--ai)}.epa{color:var(--epa)}.raw{color:var(--raw)}
.ref-box{display:flex;justify-content:space-between;align-items:center;flex-wrap:wrap;gap:10px;padding:14px 18px}
.legend{display:flex;gap:14px;flex-wrap:wrap;font-size:.8rem;margin:4px 0 8px}
canvas{width:100%;height:220px;display:block}
details summary{cursor:pointer}
@media (max-width:520px){.row{gap:8px}.row .panel{padding:10px}.num{font-size:1.3rem}#aqi{font-size:4.2rem}}
@media (prefers-reduced-motion:reduce){#pin{transition:none}}
</style>
</head>
<body>
<main class="wrap">
  <header>
    <div>
      <h1>Trạm quan trắc không khí</h1>
      <div class="muted">ESP32-S3, PM2.5 hiệu chỉnh theo độ ẩm (EPA và mô hình hồi quy)</div>
    </div>
    <div style="text-align:right">
      <div class="controls">
        <button class="btn" id="btn-scale" onclick="toggleScale()">Thang: US AQI</button>
        <button class="btn" id="btn-theme" onclick="toggleTheme()">Giao diện: Tự động</button>
      </div>
      <div class="muted" id="uptime" style="margin-top:4px">Đang đồng bộ…</div>
    </div>
  </header>

  <section class="panel hero" id="hero">
    <div class="top">
      <div id="aqi">--</div>
      <div>
        <div id="status-text">Đang đọc cảm biến…</div>
        <div class="muted" id="src-text">US AQI</div>
        <div class="muted" id="nc-text"></div>
        <div id="alarm-text">Còi cảnh báo: --</div>
        <div id="conf-text" class="muted"></div>
        <div id="ins-text" class="muted"></div>
      </div>
    </div>
    <div class="scale"><i></i><i></i><i></i><i></i><i></i><i></i><b id="pin"></b></div>
    <div class="muted">AQI lớn ở trên là giá trị tức thời; NowCast (trung bình trọng số 12h) dùng để đối chiếu với các app và trạm chuẩn.</div>
  </section>

  <section class="panel ref-box">
    <div>
      <strong>Tham khảo khu vực: Số 1 Giải Phóng (tedp.vn)</strong>
      <div class="muted"><span id="ref-time-lbl">Đang chờ đồng bộ dữ liệu tham khảo…</span><span id="ref-note"></span></div>
    </div>
    <div style="text-align:right">
      <div class="num" style="font-size:1.4rem"><span id="ref-pm">--</span><small>µg/m³</small></div>
      <div class="muted" id="ref-bias">Chênh lệch: --</div>
    </div>
  </section>

  <div class="row">
    <div class="panel"><div class="muted">PM2.5 AI</div><div class="num ai"><span id="pm_ai">--</span><small>µg/m³</small></div></div>
    <div class="panel"><div class="muted">PM2.5 EPA</div><div class="num epa"><span id="pm_epa">--</span><small>µg/m³</small></div></div>
    <div class="panel"><div class="muted">PM2.5 thô (cf_1)</div><div class="num raw"><span id="pm_raw">--</span><small>µg/m³</small></div><div class="muted">sau lọc: <span id="pm_filt">--</span></div></div>
  </div>

  <div class="row">
    <div class="panel"><div class="muted">Nhiệt độ</div><div class="num"><span id="temp">--</span><small>°C</small></div></div>
    <div class="panel"><div class="muted">Độ ẩm <span id="env-src"></span></div><div class="num"><span id="rh">--</span><small>%</small></div></div>
    <div class="panel"><div class="muted">Áp suất</div><div class="num"><span id="press">--</span><small>hPa</small></div></div>
  </div>

  <section class="panel">
    <strong>So sánh PM2.5 trong 1 phút gần nhất</strong>
    <div class="legend"><span class="ai">● AI</span><span class="epa">● EPA</span><span class="raw">┅ Cảm biến thô (chưa lọc)</span><span class="muted">AI và EPA tính từ số liệu đã lọc trung vị</span></div>
    <canvas id="chart"></canvas>
  </section>

  <details class="panel" id="diag">
    <summary><strong>Chẩn đoán hệ thống</strong></summary>
    <div class="muted" id="diag-body" style="margin-top:8px">Đang tải…</div>
  </details>

  <footer class="muted">Dữ liệu đối chiếu EPA (DOI: 10.23719/1522388) &amp; QĐ 1459/QĐ-TCMT (VN AQI)</footer>
</main>

<script>
const $ = id => document.getElementById(id);
const hist = {ai:[], epa:[], raw:[]}, MAX = 30;
const levels = [[50,'Tốt','#22c55e'],[100,'Trung bình','#facc15'],[150,'Kém (nhóm nhạy cảm)','#f97316'],[200,'Xấu','#ef4444'],[300,'Rất xấu','#a855f7'],[500,'Nguy hại','#7f1d1d']];
const srcName = {
  humid: 'độ ẩm cao, có thể là hơi nước hoặc sương nên số đo kém tin cậy',
  smoke: 'tỷ lệ hạt mịn cao và đang tăng nhanh, giống khói hoặc nấu ăn',
  coarse: 'nhiều hạt thô, giống bụi bay hoặc bụi đường',
  general: 'bụi mịn nói chung'
};

function safeGet(k, def) {
  try { return localStorage.getItem(k) || def; } catch (e) { return def; }
}
function safeSet(k, v) {
  try { localStorage.setItem(k, v); } catch (e) {}
}

let useVnAqi = safeGet('aqi_scale', 'us') === 'vn';
let themeMode = safeGet('ui_theme', 'auto');
let extData = {ref_ok: false, ref_pm: 0, ref_time: '', night_mute: false, time_str: ''};

function applyPrefs() {
  $('btn-scale').textContent = 'Thang: ' + (useVnAqi ? 'VN AQI' : 'US AQI');
  const map = {auto: 'Tự động', light: 'Sáng', dark: 'Tối'};
  $('btn-theme').textContent = 'Giao diện: ' + (map[themeMode] || 'Tự động');
  if (themeMode === 'auto') document.documentElement.removeAttribute('data-theme');
  else document.documentElement.setAttribute('data-theme', themeMode);
}

function toggleScale() {
  useVnAqi = !useVnAqi;
  safeSet('aqi_scale', useVnAqi ? 'vn' : 'us');
  applyPrefs();
  update();
}

function toggleTheme() {
  const order = ['auto', 'light', 'dark'];
  themeMode = order[(order.indexOf(themeMode) + 1) % order.length];
  safeSet('ui_theme', themeMode);
  applyPrefs();
  draw();
}

function calcVnAqi(pm) {
  const bp = [[0,25,0,50],[25,50,50,100],[50,80,100,150],[80,150,150,200],[150,250,200,300],[250,350,300,400],[350,500,400,500]];
  if (pm <= 0) return 0;
  for (const [cL, cH, iL, iH] of bp) {
    if (pm <= cH) return Math.round(((iH - iL) / (cH - cL)) * (pm - cL) + iL);
  }
  return 500;
}

function draw() {
  const c = $('chart'), x = c.getContext('2d'), r = c.getBoundingClientRect(), d = window.devicePixelRatio || 1;
  c.width = r.width * d; c.height = r.height * d; x.scale(d, d);
  const css = getComputedStyle(document.documentElement);
  const col = n => css.getPropertyValue(n).trim();
  const max = Math.ceil(Math.max(30, ...hist.ai, ...hist.epa, ...hist.raw) / 10) * 10;
  const L = 30, T = 10, w = r.width - L - 6, h = r.height - T * 2;
  x.font = '11px system-ui'; x.fillStyle = col('--muted'); x.strokeStyle = col('--line');
  for (let i = 0; i <= 4; i++) {
    const y = T + h * i / 4;
    x.beginPath(); x.moveTo(L, y); x.lineTo(L + w, y); x.stroke();
    x.fillText(Math.round(max * (1 - i / 4)), 2, y + 4);
  }
  [['raw',1.5,[4,4]], ['epa',2,[]], ['ai',3,[]]].forEach(([k, width, dash]) => {
    x.strokeStyle = col('--' + k); x.lineWidth = width; x.setLineDash(dash); x.lineJoin = 'round';
    x.beginPath();
    hist[k].forEach((v, i) => {
      const px = L + w * i / (MAX - 1);
      const py = T + h * (1 - v / max);
      i === 0 ? x.moveTo(px, py) : x.lineTo(px, py);
    });
    x.stroke();
  });
}

async function getJson(url, ms) {
  const ctl = new AbortController();
  const t = setTimeout(() => ctl.abort(), ms);
  try {
    const res = await fetch(url, {cache: 'no-store', signal: ctl.signal});
    if (!res.ok) throw new Error(res.status);
    return await res.json();
  } finally {
    clearTimeout(t);
  }
}

const confMsg = {
  1: '⚠️ Độ ẩm > 85%: dữ liệu bụi kém tin cậy',
  2: '⚠️ Mất cảm biến độ ẩm: đang dùng độ ẩm giả định 65%'
};

async function update() {
  try {
    const d = await getJson('/api/data', 4000);
    const clk = extData.time_str ? ' • ' + extData.time_str : '';
    $('uptime').textContent = 'Đã chạy ' + d.uptime + ' giây' + clk;
    const envName = ['không có', 'SHT31', 'BME280'][d.env_src] || '';
    $('temp').textContent  = d.env_ok   ? d.temp.toFixed(1) : '--';
    $('rh').textContent    = d.env_ok   ? d.rh : '--';
    $('env-src').textContent = d.env_ok ? '(' + envName + ')' : '';
    $('press').textContent = d.press_ok ? d.press.toFixed(0) : '--';
    if (!d.pms_ok) { offline('Chưa có dữ liệu cảm biến bụi'); return; }

    const activePm = d.aqi_src === 'ai' ? d.pm_ai : d.pm_epa;
    const dispAqi  = useVnAqi ? calcVnAqi(activePm) : d.aqi;
    const scaleLbl = useVnAqi ? 'VN AQI (QĐ 1459)' : 'US AQI';

    $('aqi').textContent = dispAqi;
    $('src-text').textContent = scaleLbl + ', tức thời từ PM2.5 ' + (d.aqi_src === 'ai' ? 'mô hình hồi quy' : 'công thức EPA');

    if (d.nc_ok && typeof d.pm_nc === 'number') {
      const ncAqi = useVnAqi ? calcVnAqi(d.pm_nc) : d.aqi_nc;
      $('nc-text').textContent = scaleLbl + ' NowCast 12h (so với app/trạm chuẩn): ' + ncAqi + ' (' + d.pm_nc.toFixed(1) + ' µg/m³)';
    } else {
      $('nc-text').textContent = 'NowCast: cần ít nhất 2 giờ dữ liệu liên tục';
    }

    $('pm_ai').textContent = d.pm_ai.toFixed(1);
    $('pm_epa').textContent = d.pm_epa.toFixed(1);
    $('pm_raw').textContent = d.pm_raw;
    $('pm_filt').textContent = d.pm_filt;

    const lv = levels.find(l => dispAqi <= l[0]) || levels[levels.length - 1];
    $('status-text').textContent = d.warmup ? 'Đang khởi động cảm biến bụi…' : lv[1];
    $('hero').style.setProperty('--tone', d.warmup ? '#94a3b8' : lv[2]);
    $('pin').style.left = Math.min(dispAqi / 5, 100) + '%';

    // Ưu tiên trạng thái thật của còi, sau đó mới giải thích chế độ ban đêm
    if (d.warmup) {
      $('alarm-text').textContent = 'Còi cảnh báo: tạm tắt khi khởi động';
    } else if (d.alarm) {
      $('alarm-text').textContent = '🔔 Còi cảnh báo đang kêu';
    } else if (extData.night_mute) {
      $('alarm-text').textContent = '🌙 Ban đêm: còi chỉ báo động khi US AQI > 200';
    } else {
      $('alarm-text').textContent = 'Còi cảnh báo: tắt';
    }

    const msg = confMsg[d.conf] || '';
    $('conf-text').textContent = msg;
    $('conf-text').className = msg ? 'muted warn' : 'muted';

    // Cảnh báo bụi tăng nhanh và gợi ý nguồn bụi (heuristic, chỉ để tham khảo, không ảnh hưởng còi)
    const parts = [];
    if (!d.warmup && d.rise) parts.push('⚠️ Bụi đang tăng nhanh (+' + d.rise_d.toFixed(1) + ' µg/m³ trong khoảng 3 phút)');
    if (!d.warmup && srcName[d.src]) parts.push('Gợi ý nguồn (chưa kiểm chứng): ' + srcName[d.src]);
    $('ins-text').textContent = parts.join(' • ');
    $('ins-text').className = (!d.warmup && d.rise) ? 'muted warn' : 'muted';

    if (extData.ref_ok) {
      const cmpPm = (d.nc_ok && typeof d.pm_nc === 'number') ? d.pm_nc : activePm;
      const cmpLabel = (d.nc_ok && typeof d.pm_nc === 'number') ? 'NowCast' : 'tức thời';
      const diff = cmpPm - extData.ref_pm;
      const sign = diff >= 0 ? '+' : '';
      const tol = Math.max(15, extData.ref_pm * 0.30);
      $('ref-pm').textContent = extData.ref_pm.toFixed(1);
      $('ref-time-lbl').textContent = 'Số liệu giờ ' + extData.ref_time + ' • ';
      $('ref-note').textContent = Math.abs(diff) <= tol
        ? 'Cùng mặt bằng khu vực (' + cmpLabel + ')'
        : 'Chênh lệch vị trí/vi khí hậu (' + cmpLabel + ')';
      $('ref-bias').textContent = 'Chênh lệch (' + cmpLabel + '): ' + sign + diff.toFixed(1) + ' µg/m³';
    }

    for (const k in hist) {
      hist[k].push(d['pm_' + k]);
      if (hist[k].length > MAX) hist[k].shift();
    }
    draw();
  } catch (e) {
    offline('Mất kết nối với ESP32');
  }
}

async function updateExt() {
  try {
    extData = await getJson('/api/ext', 4000);
  } catch (e) {}
}

function offline(msg) {
  $('status-text').textContent = msg;
  $('hero').style.setProperty('--tone', '#94a3b8');
  ['aqi','pm_ai','pm_epa','pm_raw','pm_filt'].forEach(id => $(id).textContent = '--');
  $('alarm-text').textContent = 'Còi cảnh báo: --';
  $('conf-text').textContent = '';
  $('nc-text').textContent = '';
  $('ins-text').textContent = '';
}

async function updateDiag() {
  if (!$('diag').open) return;
  try {
    const g = await getJson('/api/diag', 4000);
    const bad = g.pms_cks_err + g.pms_len_err;
    $('diag-body').innerHTML =
      'Khung PMS5003 hợp lệ: <b>' + g.pms_frames + '</b>, lỗi checksum: <b>' + g.pms_cks_err + '</b>, lỗi độ dài: <b>' + g.pms_len_err + '</b>' +
      (bad ? '' : ' (không lỗi)') + '<br>' +
      'Vòng lặp cảm biến dài nhất: <b>' + (g.loop_us_max / 1000).toFixed(1) + ' ms</b> (đã gồm 16 ms chờ SHT31 đo xong), làm tươi OLED dài nhất: <b>' + (g.oled_us_max / 1000).toFixed(1) + ' ms</b><br>' +
      'Stack trống tối thiểu: cảm biến <b>' + g.sensor_stack_free + ' B</b>, mạng <b>' + g.net_stack_free + ' B</b><br>' +
      'Heap trống: <b>' + g.heap_free + ' B</b> (thấp nhất <b>' + g.heap_min + ' B</b>)<br>' +
      'WiFi: <b>' + g.rssi + ' dBm</b>, lý do khởi động gần nhất: <b>' + g.reset + '</b>';
  } catch (e) {
    $('diag-body').textContent = 'Không đọc được dữ liệu chẩn đoán';
  }
}

async function poll() {
  await update();
  setTimeout(poll, 2000);
}

applyPrefs();
updateExt();
poll();
setInterval(updateExt, 15000);
setInterval(updateDiag, 5000);
$('diag').addEventListener('toggle', updateDiag);
addEventListener('resize', draw);
</script>
</body>
</html>
)rawliteral";
