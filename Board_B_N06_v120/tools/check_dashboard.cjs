// Smoke test JavaScript thật nhúng trong firmware, dùng DOM/fetch giả trên Node.
// Kiểm tra trạng thái, lọc lịch sử, nguồn giả lập và dữ liệu không bị chèn thành HTML.
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const vm = require('node:vm');
const source = fs.readFileSync(path.join(__dirname, '../src/web_server.cpp'), 'utf8');
const html = source.split('R"HTML(')[1].split(')HTML"')[0];
const script = html.split('<script>')[1].split('</script>')[0];
class Element {
    constructor(){ this.children=[]; this.value='all'; this.textContent=''; this.className=''; this.handlers={}; }
    appendChild(child){ this.children.push(child); return child; }
    replaceChildren(){ this.children=[]; }
    addEventListener(name, handler){ this.handlers[name]=handler; }
}
const elements = new Map();
const el = id => { if(!elements.has(id))elements.set(id,new Element()); return elements.get(id); };
let state={fanOn:true,mode:'auto',sourceValid:true,temperature:33,sampleSource:'test',mqttConnected:true,
    espNowReady:true,firmwareVersion:'1.2.0',ip:'192.0.2.1',outputConfigured:true,updating:false,n06HighTemperature:true};
const row=(id,type)=>({id,type,epoch:0,bootId:'000000ab',uptimeMs:5000,mode:'auto',fanOn:true,sampleSource:'test',temperature:33});
let events={saved:true,filesystemReady:true,pending:0,dropped:0,recoveryWarning:false,
    events:[row(4,'TEMPERATURE_HIGH'),row(3,'DATA_RESTORED'),row(2,'MODE_CHANGED'),row(1,'<script>alert(1)</script>')]};
const calls=[];
let failHistory=false;
const context=vm.createContext({console,Date,Number,Error,document:{getElementById:el,createElement:()=>new Element()},
    setInterval(){},fetch:async(url,options)=>{
        calls.push([url,options]);
        if(url==='/api/events')return {ok:!failHistory,status:failHistory?503:200,json:async()=>events};
        if(url==='/api/fan'){state={...state,fanOn:JSON.parse(options.body).on};}
        return {ok:true,json:async()=>state};
    }});
const flush=()=>new Promise(resolve=>setImmediate(resolve));
(async()=>{
    vm.runInContext(script,context);
    await flush();
    assert.equal(el('fan').textContent,'ON');
    assert.equal(el('on').disabled,true); // Auto phải khóa nút tay.
    assert.match(el('sensor').textContent,/số giả/);
    assert.match(el('alert').textContent,/nhiệt độ cao/);
    assert.equal(el('events').children.length,4);
    assert.match(el('events').children[0].children[1].textContent,/Phiên 000000ab/);
    assert.equal(el('events').children[3].children[2].textContent,'<script>alert(1)</script>');
    assert.match(el('storage').textContent,/Đã lưu trên board/);
    el('filter').value='temperature';
    el('filter').handlers.change();
    assert.equal(el('events').children.length,1);
    el('filter').value='sensor';
    el('filter').handlers.change();
    assert.equal(el('events').children.length,1);
    state={...state,mode:'manual',sourceValid:false};
    await vm.runInContext('refresh()',context);
    assert.equal(el('on').disabled,false);
    assert.match(el('alert').textContent,/Chưa có mẫu hợp lệ/);
    await vm.runInContext("send('/api/fan',{on:false})",context);
    assert.equal(el('fan').textContent,'OFF');
    const sent=calls.find(c=>c[0]==='/api/fan');
    assert.deepEqual(JSON.parse(sent[1].body),{on:false});
    failHistory=true;
    await vm.runInContext('refreshEvents()',context);
    assert.match(el('storage').textContent,/dữ liệu cũ/);
    assert.match(html,/href="\/api\/events.csv"/);
    console.log('PASS dashboard: live status, simulated label, filters, no HTML injection, Manual command, stale-history warning, CSV link.');
})().catch(error=>{console.error(error);process.exit(1);});
