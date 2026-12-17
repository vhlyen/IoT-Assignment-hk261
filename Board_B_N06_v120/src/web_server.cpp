/*
 * T07 — WEB CHẠY TRỰC TIẾP TRÊN B
 * HTML/CSS/JavaScript đều nằm trong firmware, không cần tải CDN từ Internet.
 * Task HTTP riêng tiếp tục phục vụ LAN khi task MQTT đang thử kết nối lại.
 */
#include "web_server.h"
#include "board_config.h"
#include "fan_control.h"
#include "coreiot_client.h"
#include "espnow_receiver.h"
#include "event_log.h"
#include <WebServer.h>
#include <WiFi.h>
#include <cstring>
#include <memory>
#include <new>

namespace {
WebServer server(board_config::WebPort);
const char page[] PROGMEM = R"HTML(<!doctype html>
<html lang="vi"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>Điều khiển quạt · Board B</title>
<style>
:root{font:17px system-ui,sans-serif;color:#18332b;background:#edf4f0}
body{max-width:650px;margin:45px auto;padding:0 20px}h1{font-size:30px;letter-spacing:-1px}
.card{background:#fff;border-radius:20px;padding:24px;box-shadow:0 8px 25px #163b2410;margin:18px 0}
.value{font-size:46px;font-weight:700;margin:12px 0}.muted{color:#596f65}
.row{display:flex;gap:12px;flex-wrap:wrap}button{font:inherit;border:0;border-radius:12px;padding:14px 23px;cursor:pointer;background:#e5eee9;color:#18332b}
.primary{background:#17684b;color:white}button:disabled{opacity:.45;cursor:default}
#message{min-height:25px;color:#9f381f}small{font-size:14px}
body{max-width:1100px}.grid{display:grid;grid-template-columns:1fr 1fr;gap:18px}.grid .card{margin:0}
.top{display:flex;justify-content:space-between;align-items:center;gap:15px;flex-wrap:wrap}
.badge{display:inline-block;border-radius:30px;background:#e5eee9;padding:7px 13px;font-size:14px}
.danger{background:#fff0eb;color:#a43c20}.ok{background:#e0f4e9;color:#17684b}
.table-wrap{overflow-x:auto}table{border-collapse:collapse;width:100%;font-size:14px;white-space:nowrap}
th,td{text-align:left;padding:12px 9px;border-bottom:1px solid #e6eeea}th{color:#596f65;font-size:12px}
td.event{white-space:normal;min-width:180px}a.button{display:inline-block;text-decoration:none;color:#17684b;background:#e5eee9;border-radius:10px;padding:10px 15px}
select{font:inherit;padding:9px;border:1px solid #cedbd5;border-radius:10px;background:white}
#storage{margin:15px 0;font-size:14px}#alert{margin:16px 0}.note{font-size:14px;line-height:1.6}
@media(max-width:740px){.grid{grid-template-columns:1fr}body{margin:22px auto;padding:0 12px}.card{padding:18px}h1{font-size:27px}}
</style></head><body>
<p class="muted">BTL IoT · Board B · N06</p><h1>Điều khiển quạt & nhật ký sự kiện</h1>
<div id="alert" class="badge">Đang kiểm tra dữ liệu từ A…</div><div class="grid">
<section class="card"><div>Trạng thái đầu ra</div><div id="fan" class="value">Đang kết nối…</div>
<div id="mode" class="muted"></div><p id="sensor"></p><small id="links" class="muted"></small></section>
<section class="card"><p>Chọn chế độ</p><div class="row">
<button id="manual" onclick="send('/api/mode',{mode:'manual'})">Manual</button>
<button id="auto" onclick="send('/api/mode',{mode:'auto'})">Auto</button></div>
<p>Bật/tắt trong Manual</p><div class="row">
<button id="on" class="primary" onclick="send('/api/fan',{on:true})">Bật quạt</button>
<button id="off" onclick="send('/api/fan',{on:false})">Tắt quạt</button></div>
<p id="message" role="status"></p></section></div>
<section class="card"><div class="top"><div><h2>Nhật ký sự kiện</h2><small class="muted">64 sự kiện gần nhất · Mới nhất ở trên · Ghi khi trạng thái thay đổi</small></div>
<a class="button" href="/api/events.csv">Xuất CSV</a></div>
<div id="storage" role="status">Đang đọc nhật ký từ board…</div>
<div class="top"><label>Lọc: <select id="filter"><option value="all">Tất cả</option><option value="temperature">Nhiệt độ</option><option value="sensor">Dữ liệu / kết nối A</option><option value="control">Điều khiển</option></select></label><small id="eventCount" class="muted"></small></div>
<div class="table-wrap"><table><thead><tr><th>ID</th><th>THỜI GIAN / PHIÊN</th><th>SỰ KIỆN</th><th>NHIỆT ĐỘ</th><th>NGUỒN</th><th>CHẾ ĐỘ / QUẠT</th></tr></thead><tbody id="events"></tbody></table></div>
<p class="note muted">Cảnh báo nóng: từ 32°C; kết thúc khi xuống 30°C. Giữa hai ngưỡng giữ trạng thái cảnh báo. Mất mẫu quá 15 giây được ghi riêng, không coi là nhiệt độ bình thường. Đây là bộ phát hiện cục bộ N06, hoạt động độc lập với Rule Chain trên CoreIOT.</p>
<p class="note muted">Thời gian có giờ lịch khi board đồng bộ được NTP; trước đó dùng mã phiên và thời gian từ lúc khởi động. Số dòng lưu có giới hạn; CSV dùng để lưu bằng chứng lâu dài.</p>
</section><small id="version" class="muted"></small>
<script>
const el=id=>document.getElementById(id);
const messages={auto_mode:'Đang ở Auto. Chuyển về Manual để bật/tắt tay.',
updating:'Đang cập nhật firmware. Quạt được giữ OFF.',
output_not_configured:'Chưa cấu hình chân điều khiển quạt.',
invalid_json:'Nội dung gửi chưa hợp lệ.',invalid_on:'Lệnh bật/tắt cần đúng kiểu boolean.',
invalid_mode:'Chế độ phải là manual hoặc auto.'};
let busy=false;
let history=[];
const eventLabels={BOOT:'B khởi động',DATA_READY:'Nhận mẫu đầu từ A',DATA_LOST:'Mất dữ liệu từ A (>15s)',DATA_RESTORED:'Dữ liệu từ A đã phục hồi',SENSOR_INVALID:'A báo mẫu không hợp lệ',SENSOR_RECOVERED:'Mẫu cảm biến hợp lệ trở lại',TEMPERATURE_HIGH:'Nhiệt độ cao (≥32°C)',TEMPERATURE_NORMAL:'Nhiệt độ về bình thường (≤30°C)',MODE_CHANGED:'Chuyển chế độ',FAN_ON:'Đầu ra quạt ON',FAN_OFF:'Đầu ra quạt OFF',SOURCE_CHANGED:'Đổi nguồn dữ liệu'};
const sourceName=s=>s==='test'?'Giả lập':s==='sensor'?'Cảm biến':'Chưa có';
function eventTime(e){
return e.epoch?new Date(e.epoch*1000).toLocaleString('vi-VN',{timeZone:'Asia/Ho_Chi_Minh',hour12:false})+' (VN)':
'Phiên '+e.bootId+' +'+(e.uptimeMs/1000).toFixed(1)+'s';
}
function drawEvents(){
const group=el('filter').value;
const rows=history.filter(e=>group==='all'||(group==='temperature'&&e.type.startsWith('TEMPERATURE_'))||
(group==='sensor'&&/^(DATA_|SENSOR_|SOURCE_)/.test(e.type))||(group==='control'&&/^(MODE_|FAN_)/.test(e.type)));
el('events').replaceChildren();
for(const e of rows){
const tr=document.createElement('tr');
const values=[e.id,eventTime(e),eventLabels[e.type]||e.type,e.temperature==null?'—':Number(e.temperature).toFixed(2)+' °C',sourceName(e.sampleSource),e.mode+' / '+(e.fanOn?'ON':'OFF')];
values.forEach((value,index)=>{const td=document.createElement('td');td.textContent=value;if(index===2)td.className='event';tr.appendChild(td);});
el('events').appendChild(tr);
}
if(!rows.length){const tr=document.createElement('tr');const td=document.createElement('td');td.colSpan=6;td.textContent='Chưa có sự kiện phù hợp.';tr.appendChild(td);el('events').appendChild(tr);}
el('eventCount').textContent=rows.length+'/'+history.length+' dòng';
}
el('filter').addEventListener('change',drawEvents);
async function refreshEvents(){
try{const r=await fetch('/api/events',{cache:'no-store'});if(!r.ok)throw Error('HTTP '+r.status);const d=await r.json();history=d.events;drawEvents();
const ok=d.saved&&d.dropped===0;
el('storage').className=ok?'muted':'badge danger';
el('storage').textContent=(d.saved?'Đã lưu trên board.':d.filesystemReady?'Đang chờ lưu / đang thử lại ('+d.pending+' sự kiện).':'Chỉ lưu RAM: filesystem chưa sẵn sàng.')+
(d.recoveryWarning?' Đã phát hiện một bản lưu lỗi; sử dụng bản hợp lệ nếu có.':'')+
(d.dropped?' Cảnh báo: queue đầy, đã bỏ '+d.dropped+' sự kiện.':'');
}catch(e){el('storage').className='badge danger';el('storage').textContent='Không tải được nhật ký. Các dòng đang thấy có thể là dữ liệu cũ.';}
}
// Vẽ lại từ trạng thái B trả về; không tự đoán quạt ON chỉ vì vừa bấm nút.
function render(s){
el('fan').textContent=s.fanOn?'ON':'OFF';
el('mode').textContent='Chế độ: '+s.mode+(s.updating?' · Đang cập nhật':'');
el('sensor').textContent=s.sourceValid?'Nhiệt độ từ A: '+s.temperature.toFixed(2)+' °C'+
(s.sampleSource==='test'?' (số giả)':''):'Chưa có số đo hợp lệ còn mới từ A';
el('links').textContent='CoreIOT: '+(s.mqttConnected?'đã kết nối':'chưa kết nối')+
' · ESP-NOW: '+(s.espNowReady?'đã bật':'chưa cấu hình');
el('version').textContent='Firmware '+s.firmwareVersion+' · '+s.ip;
el('alert').className='badge '+(!s.sourceValid||s.n06HighTemperature?'danger':'ok');
el('alert').textContent=!s.sourceValid?'Chưa có mẫu hợp lệ còn mới từ A':
(s.n06HighTemperature?'Cảnh báo nhiệt độ cao':'Nhiệt độ bình thường')+' · '+sourceName(s.sampleSource);
['on','off'].forEach(id=>el(id).disabled=busy||s.mode!=='manual'||s.updating||(!s.outputConfigured&&id==='on'));
['manual','auto'].forEach(id=>el(id).disabled=busy||s.updating);
if(!s.outputConfigured&&!busy)el('message').textContent=messages.output_not_configured;
}
// Poll trạng thái; dùng no-store để không lấy kết quả cũ từ cache trình duyệt.
async function refresh(){
try{const r=await fetch('/api/state',{cache:'no-store'});render(await r.json());}
catch(e){el('message').textContent='Mất kết nối tới board. Kiểm tra Wi-Fi và IP.';el('alert').className='badge danger';el('alert').textContent='Mất kết nối web — trạng thái hiển thị có thể đã cũ.';}
}
// Gửi JSON bằng POST. Khóa thao tác trong lúc chờ, rồi hiển thị kết quả server.
async function send(url,body){
if(busy)return;busy=true;el('message').textContent='Đang gửi…';
try{const r=await fetch(url,{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify(body)});
const s=await r.json();busy=false;render(s);
el('message').textContent=r.ok?'Đã cập nhật.':(messages[s.error]||s.error||'Không thực hiện được lệnh.');}
catch(e){busy=false;el('message').textContent='Không gửi được lệnh. Kiểm tra kết nối.';}
}
refresh();refreshEvents();setInterval(()=>{if(!busy)refresh();},1500);setInterval(refreshEvents,3000);
</script></body></html>)HTML";

// Trả snapshot hiện tại và mã HTTP. Lỗi vẫn kèm trạng thái để giao diện cập nhật đúng.
void sendState(int status = 200, const char* error = nullptr) {
    StaticJsonDocument<1024> doc;
    writeStateJson(doc.to<JsonObject>());
    doc["mqttConnected"] = coreiotConnected();
    doc["espNowReady"] = espNowReady();
    doc["ip"] = WiFi.localIP().toString();
    if (error != nullptr) doc["error"] = error;
    String body;
    serializeJson(doc, body);
    server.sendHeader("Cache-Control", "no-store");
    server.send(status, "application/json; charset=utf-8", body);
}
// POST chỉ nhận JSON ngắn đúng Content-Type. Kiểm tra kiểu dữ liệu ở từng route sau khi parse.
bool parseBody(StaticJsonDocument<256>& doc) {
    if (!server.header("Content-Type").startsWith("application/json")) {
        sendState(415, "content_type_json_required");
        return false;
    }
    const String body = server.arg("plain");
    if (body.length() == 0 || body.length() > 200) {
        sendState(400, "invalid_json");
        return false;
    }
    if (deserializeJson(doc, body) || !doc.is<JsonObject>()) {
        sendState(400, "invalid_json");
        return false;
    }
    return true;
}

// Gửi từng dòng JSON/CSV để không cần giữ cả chuỗi lịch sử lớn trên stack.
// Snapshot lấy một lần, nhả mutex trước khi chờ mạng của trình duyệt.
void sendEvents(bool csv) {
    std::unique_ptr<event_log::Record[]> rows(new (std::nothrow) event_log::Record[event_log::Capacity]);
    if (!rows) { server.send(503, "application/json", "{\"error\":\"not_enough_memory\"}"); return; }
    event_log::Status status{};
    const size_t count = event_log::snapshot(rows.get(), event_log::Capacity, status);
    server.sendHeader("Cache-Control", "no-store");
    if (csv) server.sendHeader("Content-Disposition", "attachment; filename=\"N06_events_B.csv\"");
    server.setContentLength(CONTENT_LENGTH_UNKNOWN);
    server.send(200, csv ? "text/csv; charset=utf-8" : "application/json; charset=utf-8", "");
    if (csv) {
        server.sendContent("id,epoch_utc,boot_id,uptime_ms,event,temperature_c,source,mode,fan_on,reason\r\n");
    } else {
        StaticJsonDocument<384> doc;
        doc["filesystemReady"] = status.filesystemReady;
        doc["saved"] = status.saved;
        doc["pending"] = status.pending;
        doc["dropped"] = status.dropped;
        doc["recoveryWarning"] = status.recoveryWarning;
        doc["capacity"] = event_log::Capacity;
        String start;
        serializeJson(doc, start);
        start.remove(start.length() - 1);
        start += ",\"events\":[";
        server.sendContent(start);
    }
    for (size_t i = 0; i < count; ++i) {
        const auto& r = rows[i];
        String line;
        if (csv) {
            char buffer[256], temperature[24] = "";
            if (r.flags & event_log::TemperatureValid)
                snprintf(temperature, sizeof(temperature), "%.2f", r.temperatureCentiC / 100.0f);
            snprintf(buffer, sizeof(buffer), "%lu,%lu,%08lx,%lu,%s,%s,%s,%s,%d,%s\r\n",
                     static_cast<unsigned long>(r.id), static_cast<unsigned long>(r.epoch),
                     static_cast<unsigned long>(r.bootId), static_cast<unsigned long>(r.uptimeMs),
                     event_log::typeName(event_log::Type(r.type)), temperature,
                     (r.flags & event_log::HasSource) ? ((r.flags & event_log::Simulated) ? "test" : "sensor") : "none",
                     fan_policy::modeName(fan_policy::Mode(r.mode)), bool(r.flags & event_log::FanIsOn),
                     fan_policy::reasonName(fan_policy::Reason(r.reason)));
            line = buffer;
        } else {
            StaticJsonDocument<640> doc;
            event_log::writeRecordJson(doc.to<JsonObject>(), r);
            serializeJson(doc, line);
            if (i > 0) line = "," + line;
        }
        server.sendContent(line);
    }
    if (!csv) server.sendContent("]}");
    server.sendContent("");
}
// Web gọi cùng commandFan/commandMode như RPC; không có bản sao trạng thái hoặc đường ghi GPIO riêng.
void setupRoutes() {
    const char* headers[] = {"Content-Type"};
    server.collectHeaders(headers, 1);
    server.on("/", HTTP_GET, [] { server.send_P(200, "text/html; charset=utf-8", page); });
    server.on("/api/state", HTTP_GET, [] { sendState(); });
    server.on("/api/events", HTTP_GET, [] { sendEvents(false); });
    server.on("/api/events.csv", HTTP_GET, [] { sendEvents(true); });
    server.on("/api/fan", HTTP_POST, [] {
        StaticJsonDocument<256> doc;
        if (!parseBody(doc)) return;
        if (!doc["on"].is<bool>()) {
            sendState(400, "invalid_on");
            return;
        }
        const auto result = commandFan(doc["on"].as<bool>());
        sendState(result == fan_policy::Error::None ? 200 : 409,
                  result == fan_policy::Error::None ? nullptr : fan_policy::errorName(result));
    });
    server.on("/api/mode", HTTP_POST, [] {
        StaticJsonDocument<256> doc;
        if (!parseBody(doc)) return;
        const char* mode = doc["mode"].is<const char*>() ? doc["mode"].as<const char*>() : "";
        if (std::strcmp(mode, "manual") != 0 && std::strcmp(mode, "auto") != 0) {
            sendState(400, "invalid_mode");
            return;
        }
        const auto result = commandMode(std::strcmp(mode, "auto") == 0
                                            ? fan_policy::Mode::Auto : fan_policy::Mode::Manual);
        sendState(result == fan_policy::Error::None ? 200 : 409,
                  result == fan_policy::Error::None ? nullptr : fan_policy::errorName(result));
    });
    server.onNotFound([] { server.send(404, "application/json", "{\"error\":\"not_found\"}"); });
}
}  // namespace

// Duy trì HTTP server và nhường CPU mỗi 5 ms. Mở IP LAN in trên Serial; không phải địa chỉ dashboard CoreIOT.
void web_server_task(void*) {
    setupRoutes();
    server.begin();
    for (;;) {
        server.handleClient();
        vTaskDelay(pdMS_TO_TICKS(5));
    }
}
