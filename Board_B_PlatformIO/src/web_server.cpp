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
#include <WebServer.h>
#include <WiFi.h>
#include <cstring>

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
</style></head><body>
<p class="muted">BTL IoT · Board B</p><h1>Điều khiển quạt</h1>
<section class="card"><div>Trạng thái đầu ra</div><div id="fan" class="value">Đang kết nối…</div>
<div id="mode" class="muted"></div><p id="sensor"></p><small id="links" class="muted"></small></section>
<section class="card"><p>Chọn chế độ</p><div class="row">
<button id="manual" onclick="send('/api/mode',{mode:'manual'})">Manual</button>
<button id="auto" onclick="send('/api/mode',{mode:'auto'})">Auto</button></div>
<p>Bật/tắt trong Manual</p><div class="row">
<button id="on" class="primary" onclick="send('/api/fan',{on:true})">Bật quạt</button>
<button id="off" onclick="send('/api/fan',{on:false})">Tắt quạt</button></div>
<p id="message" role="status"></p></section><small id="version" class="muted"></small>
<script>
const el=id=>document.getElementById(id);
const messages={auto_mode:'Đang ở Auto. Chuyển về Manual để bật/tắt tay.',
updating:'Đang cập nhật firmware. Quạt được giữ OFF.',
output_not_configured:'Chưa cấu hình chân điều khiển quạt.',
invalid_json:'Nội dung gửi chưa hợp lệ.',invalid_on:'Lệnh bật/tắt cần đúng kiểu boolean.',
invalid_mode:'Chế độ phải là manual hoặc auto.'};
let busy=false;
// Vẽ lại từ trạng thái B trả về; không tự đoán quạt ON chỉ vì vừa bấm nút.
function render(s){
el('fan').textContent=s.fanOn?'ON':'OFF';
el('mode').textContent='Chế độ: '+s.mode+(s.updating?' · Đang cập nhật':'');
el('sensor').textContent=s.sourceValid?'Nhiệt độ từ A: '+s.temperature.toFixed(2)+' °C'+
(s.sampleSource==='test'?' (số giả)':''):'Chưa có số đo hợp lệ còn mới từ A';
el('links').textContent='CoreIOT: '+(s.mqttConnected?'đã kết nối':'chưa kết nối')+
' · ESP-NOW: '+(s.espNowReady?'đã bật':'chưa cấu hình');
el('version').textContent='Firmware '+s.firmwareVersion+' · '+s.ip;
['on','off'].forEach(id=>el(id).disabled=busy||s.mode!=='manual'||s.updating||(!s.outputConfigured&&id==='on'));
['manual','auto'].forEach(id=>el(id).disabled=busy||s.updating);
if(!s.outputConfigured&&!busy)el('message').textContent=messages.output_not_configured;
}
// Poll trạng thái; dùng no-store để không lấy kết quả cũ từ cache trình duyệt.
async function refresh(){
try{const r=await fetch('/api/state',{cache:'no-store'});render(await r.json());}
catch(e){el('message').textContent='Mất kết nối tới board. Kiểm tra Wi-Fi và IP.';}
}
// Gửi JSON bằng POST. Khóa thao tác trong lúc chờ, rồi hiển thị kết quả server.
async function send(url,body){
if(busy)return;busy=true;el('message').textContent='Đang gửi…';
try{const r=await fetch(url,{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify(body)});
const s=await r.json();busy=false;render(s);
el('message').textContent=r.ok?'Đã cập nhật.':(messages[s.error]||s.error||'Không thực hiện được lệnh.');}
catch(e){busy=false;el('message').textContent='Không gửi được lệnh. Kiểm tra kết nối.';}
}
refresh();setInterval(()=>{if(!busy)refresh();},1500);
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
// Web gọi cùng commandFan/commandMode như RPC; không có bản sao trạng thái hoặc đường ghi GPIO riêng.
void setupRoutes() {
    const char* headers[] = {"Content-Type"};
    server.collectHeaders(headers, 1);
    server.on("/", HTTP_GET, [] { server.send_P(200, "text/html; charset=utf-8", page); });
    server.on("/api/state", HTTP_GET, [] { sendState(); });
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
