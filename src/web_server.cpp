#include "web_server.h"
#include "hunter_esp32.h"
#include "rtc_module.h"
#include "config_manager.h"
#include "schedule_manager.h"
#include "event_logger.h"
#include "http_client.h"
#include "mqtt_manager.h"
#include "build_number.h"
#include <ArduinoJson.h>

// HTML interface for irrigation control
const char* getMainHTML() {
    return "<!DOCTYPE html>"
           "<html><head>"
           "<title>Irrigation Controller</title>"
           "<meta name=\"viewport\" content=\"width=device-width, initial-scale=1.0\">"
           "<style>"
           "body{font-family:Arial;margin:20px;background:#f0f8ff;}"
           ".container{max-width:800px;margin:0 auto;}"
           ".card{background:white;padding:20px;margin:10px 0;border-radius:8px;box-shadow:0 2px 4px rgba(0,0,0,0.1);}"
           ".zone-grid{display:grid;grid-template-columns:repeat(auto-fit,minmax(200px,1fr));gap:10px;}"
           ".zone-card{background:#e8f4f8;padding:15px;border-radius:5px;text-align:center;}"
           ".zone-title{font-size:1.15em;font-weight:700;color:#222;margin:2px 0 2px 0;}"
           ".zone-id-label{font-size:0.85em;font-weight:400;color:#666;margin:0 0 8px 0;}"
           ".zone-active{background:#90ee90;}"
           ".zone-inactive{background:#ffcccb;}"
           "button{padding:10px 15px;margin:5px;border:none;border-radius:4px;cursor:pointer;}"
           ".start-btn{background:#4CAF50;color:white;}"
           ".stop-btn{background:#f44336;color:white;}"
           ".program-btn{background:#2196F3;color:white;}"
           ".admin-link{display:block;padding:12px;margin-top:12px;background:#1976D2;color:white;text-align:center;text-decoration:none;border-radius:4px;}"
           "input[type=\"number\"]{padding:8px;margin:5px;border:1px solid #ccc;border-radius:4px;}"
           ".status{font-weight:bold;color:#2196F3;}"
           ".time-display{font-size:18px;color:#333;}"
           ".collapsible{cursor:pointer;padding:10px;background:#2196F3;color:white;border:none;text-align:left;width:100%;font-size:16px;border-radius:4px;}"
           ".collapsible:hover{background:#1976D2;}"
           ".collapsible:after{content:'\\25BC';float:right;}"
           ".collapsible.active:after{content:'\\25B2';}"
           ".collapse-content{max-height:0;overflow:hidden;transition:max-height 0.3s ease-out;}"
           "</style></head><body>"
           "<div class=\"container\">"
           "<div class=\"card\">"
           "<h1>Irrigation Controller</h1>"
           "<div id=\"deviceIdDisplay\" style=\"margin-top:-6px;color:#555;\">Device ID: <span id=\"deviceId\">Loading...</span></div>"
           "<a class=\"admin-link\" href=\"/admin\">Device settings</a>"
           "<div class=\"status\" style=\"margin-top:6px;margin-bottom:6px\"id=\"status\"><br>System Ready</div>"
           "<div class=\"time-display\" id=\"currentTime\">Loading time...</div>"
           "<button class=\"program-btn\" onclick=\"fetchSchedules()\" style=\"margin-top:10px;width:100%;\">Fetch 5 Day Schedule</button>"
           "</div>"
           "<div class=\"card\">"
           "<button class=\"collapsible\" onclick=\"toggleCollapse(this)\">System Status</button>"
           "<div class=\"collapse-content\" id=\"systemInfo\">Loading...</div>"
           "</div>"
           "<div class=\"card\">"
           "<button class=\"collapsible\" onclick=\"toggleCollapse(this)\">Current Schedules</button>"
           "<div class=\"collapse-content\" id=\"scheduleInfo\"><div style=\"padding:10px;\">Loading...</div></div>"
           "</div>"
           "</div>"
           "<div class=\"card\">"
           "<h2>Zone Control</h2>"
           "<div class=\"zone-grid\" id=\"namedZoneGrid\"></div>"
           "<button class=\"collapsible\" onclick=\"toggleCollapse(this)\" id=\"unnamedZonesToggle\" style=\"margin-top:12px;\">Unassigned Zones</button>"
           "<div class=\"collapse-content\" id=\"unnamedZonesSection\"><div class=\"zone-grid\" id=\"unnamedZoneGrid\"></div></div>"
           "</div>"
           "<script>"
           "function initZones(){"
           "const grid=document.getElementById('namedZoneGrid');"
           "for(let i=1;i<=12;i++){"
           "const zoneCard=document.createElement('div');"
           "zoneCard.id='zoneCard'+i;"
           "zoneCard.dataset.zoneId=i;"
           "zoneCard.className='zone-card zone-inactive';"
           "zoneCard.innerHTML='<div class=\"zone-title\" id=\"zoneTitle'+i+'\">Zone '+i+'</div><div class=\"zone-id-label\" id=\"zoneIdLabel'+i+'\">Zone '+i+'</div><div id=\"zoneLastWatered'+i+'\" style=\"font-size:0.8em;color:#777;margin:0 0 10px 0;min-height:1em;\">Last watered: Unknown</div><input type=\"number\" id=\"time'+i+'\" value=\"5\" min=\"1\" max=\"240\" placeholder=\"Minutes\"><br><button class=\"start-btn\" onclick=\"startZone('+i+')\">Start</button><button class=\"stop-btn\" onclick=\"stopZone('+i+')\">Stop</button>';"
           "grid.appendChild(zoneCard);}}"
           "function startZone(zone){"
           "const time=document.getElementById('time'+zone).value;"
           "fetch('/api/start-zone?zone='+zone+'&time='+time).then(response=>response.text()).then(data=>{"
           "document.getElementById('status').textContent='Zone '+zone+' started for '+time+' minutes';"
           "updateZoneStatus(zone,true);}).catch(err=>console.error('Error:',err));}"
           "function stopZone(zone){"
           "fetch('/api/stop-zone?zone='+zone).then(response=>response.text()).then(data=>{"
           "document.getElementById('status').textContent='Zone '+zone+' stopped';"
           "updateZoneStatus(zone,false);}).catch(err=>console.error('Error:',err));}"
           "function runProgram(program){"
           "fetch('/api/run-program?program='+program).then(response=>response.text()).then(data=>{"
           "document.getElementById('status').textContent='Program '+program+' started';}).catch(err=>console.error('Error:',err));}"
           "function updateZoneStatus(zone,active){"
           "const zoneCard=document.getElementById('zoneCard'+zone);"
           "if(!zoneCard)return;"
           "zoneCard.className=active?'zone-card zone-active':'zone-card zone-inactive';}"
           "function setUnnamedVisibility(hasUnnamed){"
           "const toggle=document.getElementById('unnamedZonesToggle');"
           "const section=document.getElementById('unnamedZonesSection');"
           "if(!toggle||!section)return;"
           "toggle.style.display=hasUnnamed?'block':'none';"
           "section.style.display=hasUnnamed?'block':'none';"
           "if(!hasUnnamed){toggle.classList.remove('active');section.style.maxHeight=null;}"
           "}"
           "function adjustCollapseHeightIfOpen(btn){"
           "if(!btn)return;"
           "const content=btn.nextElementSibling;"
           "if(btn.classList.contains('active') && content){content.style.maxHeight=content.scrollHeight+'px';}"
           "}"
           "function applyZoneGroupingFromDetails(zones){"
           "const namedGrid=document.getElementById('namedZoneGrid');"
           "const unnamedGrid=document.getElementById('unnamedZoneGrid');"
           "if(!namedGrid||!unnamedGrid)return;"
           "const zoneNameMap={};"
           "if(Array.isArray(zones)){zones.forEach(z=>{if(z&&z.zone_id){zoneNameMap[String(z.zone_id)]=String(z.zone_name||'');}});}"
           "let unnamedCount=0;"
           "for(let i=1;i<=12;i++){"
           "const name=(zoneNameMap[String(i)]||'').trim();"
           "const card=document.getElementById('zoneCard'+i);"
           "if(!card)continue;"
           "if(name.length>0){namedGrid.appendChild(card);}else{unnamedGrid.appendChild(card);unnamedCount++;}"
           "}"
           "setUnnamedVisibility(unnamedCount>0);"
           "adjustCollapseHeightIfOpen(document.getElementById('unnamedZonesToggle'));"
           "}"
           "function applyZoneNames(zones){"
           "if(!Array.isArray(zones))return;"
           "zones.forEach(z=>{"
           "const zoneId=String(z.zone_id||'');"
           "if(!zoneId)return;"
           "const name=String(z.zone_name||'').trim();"
           "const titleEl=document.getElementById('zoneTitle'+zoneId);"
           "const idEl=document.getElementById('zoneIdLabel'+zoneId);"
           "if(titleEl){titleEl.textContent=name.length>0?name:('Zone '+zoneId);}"
           "if(idEl){idEl.textContent='Zone '+zoneId; idEl.style.display=name.length>0?'block':'none';}"
           "});"
           "}"
           "function applyLastWatered(lastWatered){"
           "if(!lastWatered)return;"
           "for(let i=1;i<=12;i++){"
           "const el=document.getElementById('zoneLastWatered'+i);"
           "if(!el)continue;"
           "const v=lastWatered[String(i)]||'Unknown';"
           "el.textContent='Last watered: '+v;"
           "}"
           "}"
           "function updateTime(){"
           "fetch('/api/time').then(response=>response.json()).then(data=>{"
           "document.getElementById('currentTime').textContent='Current Time: '+(data.time||'N/A');}).catch(err=>console.error('Error:',err));}"
           "function updateSystemInfo(){"
           "fetch('/api/status').then(response=>response.json()).then(data=>{"
           "if(data.system && data.system.device_id){var devEl=document.getElementById('deviceId');if(devEl){devEl.textContent=data.system.device_id;}}"
           "let html='<table style=\"width:100%;border-collapse:collapse\">';"
           "if(data.system){for(let key in data.system){html+='<tr><td style=\"padding:8px;border:1px solid #ddd;font-weight:bold\">'+key.replace(/_/g,' ').toUpperCase()+'</td><td style=\"padding:8px;border:1px solid #ddd\">'+data.system[key]+'</td></tr>';}}"
           "if(data.pump){html+='<tr><td style=\"padding:8px;border:1px solid #ddd;font-weight:bold\">PUMP STATUS</td><td style=\"padding:8px;border:1px solid #ddd\">'+data.pump.status+'</td></tr>';}"
           "if(data.rtc){for(let key in data.rtc){html+='<tr><td style=\"padding:8px;border:1px solid #ddd;font-weight:bold\">RTC '+key.replace(/_/g,' ').toUpperCase()+'</td><td style=\"padding:8px;border:1px solid #ddd\">'+data.rtc[key]+'</td></tr>';}}"
           "if(data.mqtt){for(let key in data.mqtt){var label=key.replace(/^mqtt_/,'').replace(/_/g,' ').toUpperCase();html+='<tr><td style=\"padding:8px;border:1px solid #ddd;font-weight:bold\">MQTT '+label+'</td><td style=\"padding:8px;border:1px solid #ddd\">'+data.mqtt[key]+'</td></tr>';}}"
           "if(data.zonedetails && data.zonedetails.zones){applyZoneNames(data.zonedetails.zones);applyZoneGroupingFromDetails(data.zonedetails.zones);}else{applyZoneGroupingFromDetails([]);}"
           "if(data.zone_last_watered){applyLastWatered(data.zone_last_watered);}"
           "html+='</table>';document.getElementById('systemInfo').innerHTML=html;}).catch(err=>console.error('Error:',err));}"
           "function toggleCollapse(btn){"
           "btn.classList.toggle('active');"
           "var content=btn.nextElementSibling;"
           "if(content.style.maxHeight){content.style.maxHeight=null;}else{content.style.maxHeight=content.scrollHeight+'px';}}"
           "function fetchSchedules(){"
           "document.getElementById('status').textContent='Fetching 5-day schedule...';"
           "fetch('/api/schedules/fetch?days=5',{method:'POST'}).then(response=>response.json()).then(data=>{"
           "if(data.status=='success'){document.getElementById('status').textContent='Schedule fetched successfully ('+data.days+' days)';updateScheduleInfo();}else{"
           "document.getElementById('status').textContent='Fetch failed: '+data.message;}}).catch(err=>{"
           "document.getElementById('status').textContent='Fetch error: '+err.message;console.error('Error:',err);});}"
           "async function deleteOneTimeSchedule(id){if(!window.confirm('Delete this one-time watering task?'))return;"
           "try{const response=await fetch('/api/schedules?id='+encodeURIComponent(id),{method:'DELETE'});"
           "const result=await response.json();if(!response.ok||result.status!=='success')throw new Error(result.message||'HTTP '+response.status);"
           "document.getElementById('status').textContent='One-time watering task deleted';updateScheduleInfo();"
           "}catch(error){document.getElementById('status').textContent='Could not delete watering task: '+error.message;}}"
           "function updateScheduleInfo(){"
           "Promise.all([fetch('/api/schedules').then(response=>{if(!response.ok)throw new Error('HTTP '+response.status);return response.json();}),"
           "fetch('/api/status').then(response=>response.ok?response.json():null).catch(()=>null)]).then(([data,status])=>{"
           "if(!data.schedules||data.schedules.length==0){document.getElementById('scheduleInfo').innerHTML='<div style=\"padding:10px;text-align:center;color:#999;\">No schedules found</div>';return;}"
           "const zoneNames={};const zones=status&&status.zonedetails&&status.zonedetails.zones;"
           "if(Array.isArray(zones))zones.forEach(zone=>{if(zone&&zone.zone_id)zoneNames[String(zone.zone_id)]=String(zone.zone_name||'').trim();});"
           "let html='<table style=\"width:100%;border-collapse:collapse;font-size:0.9em;\">';"
           "html+='<thead><tr style=\"background:#2196F3;color:white;\"><th style=\"padding:8px;text-align:left;\">Zone</th><th style=\"padding:8px;text-align:left;\">Time</th><th style=\"padding:8px;text-align:left;\">Duration</th><th style=\"padding:8px;text-align:left;\">Days</th><th style=\"padding:8px;text-align:left;\">Type</th><th style=\"padding:8px;text-align:left;\">Action</th></tr></thead><tbody>';"
           "data.schedules.forEach(s=>{"
           "let type=s.type==='ai'?'AI':(s.one_time?'Manual':'Basic');"
           "let days='';"
           "const dayMask=Number(s.days===undefined?s.day_mask:s.days)||0;"
           "if(s.one_time&&s.scheduled_at){const scheduledDate=s.scheduled_at.slice(0,10).split('-').map(Number);"
           "const dayName=['Sun','Mon','Tues','Wed','Thurs','Fri','Sat'][new Date(Date.UTC(scheduledDate[0],scheduledDate[1]-1,scheduledDate[2])).getUTCDay()];"
           "days=dayName+' ('+s.scheduled_at.slice(0,10)+')';}else{"
           "if(dayMask&1)days+='Sun ';"
           "if(dayMask&2)days+='Mon ';"
           "if(dayMask&4)days+='Tues ';"
           "if(dayMask&8)days+='Wed ';"
           "if(dayMask&16)days+='Thurs ';"
           "if(dayMask&32)days+='Fri ';"
           "if(dayMask&64)days+='Sat ';"
           "if(days=='')days='None';}"
           "let time=String(s.start_hour).padStart(2,'0')+':'+String(s.start_minute).padStart(2,'0');"
           "let zoneName=(zoneNames[String(s.zone)]||'').replace(/&/g,'&amp;').replace(/</g,'&lt;').replace(/>/g,'&gt;');"
           "let zone=zoneName?zoneName+' (Zone '+s.zone+')':'Zone '+s.zone;"
           "let action=s.one_time&&s.type==='basic'?'<button type=\"button\" onclick=\"deleteOneTimeSchedule('+s.id+')\" style=\"background:#c62828;color:white;padding:6px 10px;\">Delete</button>':'';"
           "html+='<tr style=\"border-bottom:1px solid #ddd;\"><td style=\"padding:8px;\">'+zone+'</td><td style=\"padding:8px;\">'+time+'</td><td style=\"padding:8px;\">'+s.duration+' min</td><td style=\"padding:8px;\">'+days+'</td><td style=\"padding:8px;\">'+type+'</td><td style=\"padding:8px;\">'+action+'</td></tr>';});"
           "html+='</tbody></table>';document.getElementById('scheduleInfo').innerHTML=html;}).catch(err=>{"
           "document.getElementById('scheduleInfo').innerHTML='<div style=\"padding:10px;color:red;\">Error loading schedules</div>';console.error('Error:',err);});}"
           "document.addEventListener('DOMContentLoaded',function(){"
           "initZones();setUnnamedVisibility(false);updateTime();updateSystemInfo();updateScheduleInfo();"
           "setInterval(updateTime,10000);setInterval(updateSystemInfo,30000);setInterval(updateScheduleInfo,60000);});"
           "</script></body></html>";
}

const char* getAdminHTML() {
    return "<!DOCTYPE html>"
           "<html><head><title>Device Settings</title>"
           "<meta name=\"viewport\" content=\"width=device-width, initial-scale=1\">"
           "<style>"
           "*{box-sizing:border-box}"
           "body{font-family:Arial,sans-serif;margin:0;padding:16px;background:#f0f8ff;color:#222;font-size:16px}"
           ".container{max-width:720px;margin:0 auto}"
           ".card{background:#fff;padding:18px;margin:12px 0;border-radius:8px;box-shadow:0 2px 4px rgba(0,0,0,.1)}"
           "h1{font-size:1.55rem;margin:0 0 8px}h2{font-size:1.15rem;margin:0 0 14px}"
           ".back{display:inline-block;margin:4px 0 14px;color:#1565c0;text-decoration:none}"
           ".field{margin:12px 0}.field label{display:block;font-weight:600;margin-bottom:6px}"
           "input:not([type=checkbox]){width:100%;min-height:46px;padding:10px;border:1px solid #9aa8b2;border-radius:5px;font:inherit}"
           "select{width:100%;min-height:46px;padding:10px;border:1px solid #9aa8b2;border-radius:5px;background:white;font:inherit}"
           ".check{display:flex;align-items:center;gap:12px;min-height:46px}.check input{width:22px;height:22px;margin:0}"
           ".hint{color:#555;font-size:.88rem;margin:5px 0 0;line-height:1.4}"
           ".uptime{margin:12px 0 0;padding:10px;background:#f2f6fa;border-radius:4px;font-weight:600;line-height:1.4}"
           "button{width:100%;min-height:50px;border:0;border-radius:5px;background:#1976d2;color:white;font-size:1rem;font-weight:700}"
           "button.danger{background:#c62828}"
           "button:disabled{opacity:.6}.notice{padding:12px;border-radius:5px;line-height:1.4}"
           ".info{background:#e8f4f8}.message{margin-top:12px}.error{background:#ffebee;color:#b71c1c}.success{background:#e8f5e9;color:#1b5e20}"
           "@media(min-width:560px){body{padding:24px}.fields{display:grid;grid-template-columns:1fr 1fr;gap:0 16px}.wide{grid-column:1/-1}}"
           "</style></head><body><main class=\"container\">"
           "<a class=\"back\" href=\"/\">&larr; Back to irrigation controls</a>"
           "<div class=\"card\"><h1>Device settings</h1>"
           "<p class=\"hint\">Settings are saved on this device. Restart it after changing the server URL or MQTT settings so the connections use the new values.</p>"
           "<div id=\"message\" class=\"notice info\" role=\"status\">Loading settings...</div>"
           "<div id=\"uptime\" class=\"uptime\" role=\"status\">Uptime: Loading...</div></div>"
           "<section class=\"card\"><h2>Add a one-time watering task</h2>"
           "<form id=\"manualScheduleForm\">"
           "<div class=\"field\"><label for=\"manual_zone\">Zone</label><select id=\"manual_zone\" required disabled><option value=\"\">Loading zones...</option></select></div>"
           "<div class=\"field\"><label for=\"manual_datetime\">Date and time</label><input id=\"manual_datetime\" type=\"datetime-local\" required><p class=\"hint\">Interpreted in the controller's configured local timezone.</p></div>"
           "<div class=\"field\"><label for=\"manual_duration\">Duration (minutes)</label><input id=\"manual_duration\" type=\"number\" min=\"1\" max=\"1440\" value=\"5\" required></div>"
           "<button id=\"addScheduleButton\" type=\"submit\">Add watering task</button>"
           "<div id=\"scheduleMessage\" class=\"notice info message\" role=\"status\">Loading available zones...</div>"
           "</form></section>"
           "<form id=\"settingsForm\">"
           "<fieldset id=\"settings\" disabled style=\"border:0;padding:0;margin:0\">"
           "<section class=\"card\"><h2>Node-RED / HTTP server</h2><div class=\"fields\">"
           "<div class=\"field wide\"><label for=\"server_url\">Server URL</label><input id=\"server_url\" type=\"url\" maxlength=\"127\" required placeholder=\"http://server:2880\"></div>"
           "<div class=\"field\"><label class=\"check\"><input id=\"server_enabled\" type=\"checkbox\"> Enable server communication</label></div>"
           "<div class=\"field\"><label for=\"device_id\">Device ID</label><input id=\"device_id\" maxlength=\"31\" required></div>"
           "<div class=\"field\"><label for=\"server_retry_interval\">Retry interval (seconds)</label><input id=\"server_retry_interval\" type=\"number\" min=\"60\" max=\"86400\" required></div>"
           "<div class=\"field\"><label for=\"server_max_retries\">Maximum retries per day</label><input id=\"server_max_retries\" type=\"number\" min=\"1\" max=\"100\" required></div>"
           "<div class=\"field\"><label for=\"schedule_fetch_hour\">Daily fetch hour (0-23)</label><input id=\"schedule_fetch_hour\" type=\"number\" min=\"0\" max=\"23\" required></div>"
           "<div class=\"field\"><label for=\"schedule_fetch_minute\">Daily fetch minute (0-59)</label><input id=\"schedule_fetch_minute\" type=\"number\" min=\"0\" max=\"59\" required></div>"
           "<div class=\"field\"><label for=\"schedule_fetch_days\">Days to fetch (1-5)</label><input id=\"schedule_fetch_days\" type=\"number\" min=\"1\" max=\"5\" required></div>"
           "</div></section>"
           "<section class=\"card\"><h2>MQTT</h2><div class=\"fields\">"
           "<div class=\"field\"><label class=\"check\"><input id=\"mqtt_enabled\" type=\"checkbox\"> Enable MQTT</label></div>"
           "<div class=\"field\"><label for=\"mqtt_broker\">Broker hostname or IP</label><input id=\"mqtt_broker\" maxlength=\"63\"></div>"
           "<div class=\"field\"><label for=\"mqtt_port\">Broker port</label><input id=\"mqtt_port\" type=\"number\" min=\"1\" max=\"65535\" required></div>"
           "<div class=\"field\"><label for=\"mqtt_username\">Username</label><input id=\"mqtt_username\" maxlength=\"31\" autocomplete=\"username\"></div>"
           "<div class=\"field\"><label for=\"mqtt_password\">New password</label><input id=\"mqtt_password\" type=\"password\" maxlength=\"63\" autocomplete=\"new-password\"><p class=\"hint\">Leave blank to keep the current password.</p></div>"
           "<div class=\"field\"><label class=\"check\"><input id=\"clear_mqtt_password\" type=\"checkbox\"> Clear saved MQTT password</label></div>"
           "<div class=\"field\"><label for=\"mqtt_topic_prefix\">Topic prefix</label><input id=\"mqtt_topic_prefix\" maxlength=\"31\"></div>"
           "<div class=\"field\"><label for=\"mqtt_keep_alive\">Keep-alive (seconds)</label><input id=\"mqtt_keep_alive\" type=\"number\" min=\"1\" max=\"300\" required></div>"
           "<div class=\"field\"><label class=\"check\"><input id=\"mqtt_retain\" type=\"checkbox\"> Retain messages</label></div>"
           "</div></section>"
           "<section class=\"card\"><h2>Time and NTP</h2><div class=\"fields\">"
           "<div class=\"field\"><label for=\"timezone\">UTC offset (hours)</label><input id=\"timezone\" type=\"number\" min=\"-12\" max=\"14\" step=\"0.5\" required></div>"
           "<div class=\"field\"><label class=\"check\"><input id=\"daylight_saving\" type=\"checkbox\"> Daylight saving time</label></div>"
           "<div class=\"field\"><label for=\"ntp_server1\">NTP server 1</label><input id=\"ntp_server1\" maxlength=\"63\" required></div>"
           "<div class=\"field\"><label for=\"ntp_server2\">NTP server 2</label><input id=\"ntp_server2\" maxlength=\"63\" required></div>"
           "<div class=\"field\"><label class=\"check\"><input id=\"auto_ntp\" type=\"checkbox\"> Automatic NTP sync</label></div>"
           "<div class=\"field\"><label for=\"sync_interval\">NTP sync interval (hours)</label><input id=\"sync_interval\" type=\"number\" min=\"1\" max=\"168\" required></div>"
           "</div></section>"
           "<section class=\"card\"><h2>Irrigation safeguards</h2><div class=\"fields\">"
           "<div class=\"field\"><label class=\"check\"><input id=\"scheduling\" type=\"checkbox\"> Enable scheduling</label></div>"
           "<div class=\"field\"><label for=\"max_runtime\">Maximum zone run time (minutes)</label><input id=\"max_runtime\" type=\"number\" min=\"1\" max=\"1440\" required></div>"
           "<div class=\"field\"><label for=\"max_enabled_zones\">Maximum enabled zones</label><input id=\"max_enabled_zones\" type=\"number\" min=\"1\" max=\"16\" required></div>"
           "<div class=\"field\"><label class=\"check\"><input id=\"pump_safety\" type=\"checkbox\"> Pump safety mode</label></div>"
           "</div></section>"
           "<div class=\"card\"><button id=\"saveButton\" type=\"submit\">Save settings</button></div>"
           "</fieldset></form>"
           "<div class=\"card\"><button id=\"rebootButton\" class=\"danger\" type=\"button\">Reboot device</button>"
           "<p class=\"hint\">The device will be temporarily unavailable while it restarts. Active watering may be affected.</p></div>"
           "</main><script>"
           "const message=document.getElementById('message');"
           "function showMessage(text,type){message.textContent=text;message.className='notice message '+type;}"
           "function formatUptime(totalSeconds){const seconds=Math.floor(totalSeconds);const days=Math.floor(seconds/86400);"
           "const hours=Math.floor((seconds%86400)/3600);const minutes=Math.floor((seconds%3600)/60);const parts=[];"
           "if(days)parts.push(days+'d');if(hours||days)parts.push(hours+'h');if(minutes||hours||days)parts.push(minutes+'m');"
           "if(!parts.length)parts.push((seconds%60)+'s');return parts.join(' ');}"
           "const scheduleMessage=document.getElementById('scheduleMessage');"
           "function showScheduleMessage(text,type){scheduleMessage.textContent=text;scheduleMessage.className='notice message '+type;}"
           "function updateScheduleMinimum(){const now=new Date(Date.now()-new Date().getTimezoneOffset()*60000);"
           "document.getElementById('manual_datetime').min=now.toISOString().slice(0,16);}"
           "async function loadManualScheduleZones(){try{const responses=await Promise.all([fetch('/api/status',{cache:'no-store'}),fetch('/api/config',{cache:'no-store'})]);"
           "for(const response of responses){if(!response.ok)throw new Error('HTTP '+response.status);}"
           "const status=await responses[0].json();const config=await responses[1].json();"
           "const names=new Map();const zones=status.zonedetails&&status.zonedetails.zones;"
           "if(Array.isArray(zones)){zones.forEach(zone=>{if(zone&&zone.zone_id)names.set(Number(zone.zone_id),String(zone.zone_name||'').trim());});}"
           "const maximum=Math.min(16,Math.max(1,Number(config.max_enabled_zones)||16));const select=document.getElementById('manual_zone');"
           "select.innerHTML='';for(let zone=1;zone<=maximum;zone++){const option=document.createElement('option');option.value=String(zone);"
           "const name=names.get(zone);option.textContent=name?name+' (Zone '+zone+')':'Zone '+zone;select.appendChild(option);}"
           "select.disabled=false;showScheduleMessage('Choose a zone, future date and time, and watering duration.','info');"
           "}catch(error){showScheduleMessage('Could not load zones: '+error.message,'error');}}"
           "document.getElementById('manualScheduleForm').addEventListener('submit',async event=>{event.preventDefault();"
           "const form=event.currentTarget;if(!form.reportValidity())return;const button=document.getElementById('addScheduleButton');button.disabled=true;"
           "showScheduleMessage('Adding watering task...','info');const params=new URLSearchParams({zone:document.getElementById('manual_zone').value,"
           "datetime:document.getElementById('manual_datetime').value,duration:document.getElementById('manual_duration').value});"
           "try{const response=await fetch('/api/schedules',{method:'POST',headers:{'Content-Type':'application/x-www-form-urlencoded'},body:params});"
           "const result=await response.json();if(!response.ok||result.status!=='success')throw new Error(result.message||'HTTP '+response.status);"
           "form.reset();document.getElementById('manual_duration').value='5';updateScheduleMinimum();"
           "showScheduleMessage('Watering task added successfully.','success');"
           "}catch(error){showScheduleMessage('Could not add watering task: '+error.message,'error');}"
           "finally{button.disabled=false;}});"
           "async function loadUptime(){const uptime=document.getElementById('uptime');try{const response=await fetch('/api/status',{cache:'no-store'});"
           "if(!response.ok)throw new Error('HTTP '+response.status);const data=await response.json();const seconds=Number(data.system&&data.system.uptime_seconds);"
           "if(!Number.isFinite(seconds))throw new Error('Uptime unavailable');const bootTime=new Date(Date.now()-seconds*1000);"
           "uptime.textContent='Uptime: '+formatUptime(seconds)+' | Approx. last boot (local time): '+bootTime.toLocaleString();"
           "}catch(error){uptime.textContent='Uptime unavailable: '+error.message;}}"
           "async function loadSettings(){try{const response=await fetch('/api/config',{cache:'no-store'});if(!response.ok)throw new Error('HTTP '+response.status);"
           "const config=await response.json();"
           "['server_enabled','mqtt_enabled','mqtt_retain','daylight_saving','auto_ntp','scheduling','pump_safety'].forEach(key=>document.getElementById(key).checked=!!config[key]);"
           "['server_url','device_id','server_retry_interval','server_max_retries','schedule_fetch_hour','schedule_fetch_minute','schedule_fetch_days','mqtt_broker','mqtt_port','mqtt_username','mqtt_topic_prefix','mqtt_keep_alive','timezone','ntp_server1','ntp_server2','sync_interval','max_runtime','max_enabled_zones'].forEach(key=>document.getElementById(key).value=config[key]===undefined?'':config[key]);"
           "document.getElementById('settings').disabled=false;showMessage('Settings loaded from the device.','info');"
           "}catch(error){showMessage('Could not load settings: '+error.message+'. Reload this page to try again.','error');}}"
           "document.getElementById('settingsForm').addEventListener('submit',async event=>{event.preventDefault();if(!event.currentTarget.reportValidity())return;window.scrollTo({top:0,behavior:'smooth'});"
           "const value=id=>document.getElementById(id).value;const number=id=>Number(value(id));const checked=id=>document.getElementById(id).checked;"
           "const config={server_url:value('server_url'),server_enabled:checked('server_enabled'),device_id:value('device_id'),"
           "server_retry_interval:number('server_retry_interval'),server_max_retries:number('server_max_retries'),schedule_fetch_hour:number('schedule_fetch_hour'),"
           "schedule_fetch_minute:number('schedule_fetch_minute'),schedule_fetch_days:number('schedule_fetch_days'),mqtt_enabled:checked('mqtt_enabled'),"
           "mqtt_broker:value('mqtt_broker'),mqtt_port:number('mqtt_port'),mqtt_username:value('mqtt_username'),mqtt_topic_prefix:value('mqtt_topic_prefix'),"
           "mqtt_keep_alive:number('mqtt_keep_alive'),mqtt_retain:checked('mqtt_retain'),timezone:value('timezone'),daylight_saving:checked('daylight_saving'),"
           "ntp_server1:value('ntp_server1'),ntp_server2:value('ntp_server2'),auto_ntp:checked('auto_ntp'),sync_interval:number('sync_interval'),"
           "scheduling:checked('scheduling'),max_runtime:number('max_runtime'),max_enabled_zones:number('max_enabled_zones'),pump_safety:checked('pump_safety')};"
           "if(checked('clear_mqtt_password'))config.clear_mqtt_password=true;else if(value('mqtt_password'))config.mqtt_password=value('mqtt_password');"
           "const button=document.getElementById('saveButton');button.disabled=true;showMessage('Saving settings...','info');"
           "try{const response=await fetch('/api/config',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify(config)});"
           "const result=await response.json();if(!response.ok||result.status!=='success')throw new Error(result.message||'HTTP '+response.status);"
           "document.getElementById('mqtt_password').value='';document.getElementById('clear_mqtt_password').checked=false;"
           "showMessage('Settings saved. Restart the device after changing the server URL or MQTT settings.','success');"
           "}catch(error){showMessage('Could not save settings: '+error.message,'error');}finally{button.disabled=false;}});"
           "document.getElementById('rebootButton').addEventListener('click',async event=>{if(!window.confirm('Reboot the irrigation controller now?'))return;"
           "window.scrollTo({top:0,behavior:'smooth'});const button=event.currentTarget;button.disabled=true;showMessage('Sending reboot request...','info');"
           "try{const response=await fetch('/api/reboot',{method:'POST'});const result=await response.json();"
           "if(!response.ok||result.status!=='success')throw new Error(result.message||'HTTP '+response.status);"
           "showMessage('Reboot requested. The device will be unavailable briefly.','success');"
           "}catch(error){showMessage('The connection closed while rebooting. Wait a moment, then reload the page.','info');}});"
           "updateScheduleMinimum();loadManualScheduleZones();loadSettings();loadUptime();setInterval(loadUptime,30000);</script></body></html>";
}

// Static members
int HunterWebServer::globalZoneID = 0;
int HunterWebServer::globalProgramID = 0;
int HunterWebServer::globalTime = 0;
int HunterWebServer::globalFlag = 0;
const int HunterWebServer::PUMP_PIN = 5;
RTCModule* HunterWebServer::rtcModule = nullptr;
ConfigManager* HunterWebServer::configManager = nullptr;
ScheduleManager* HunterWebServer::scheduleManager = nullptr;
EventLogger* HunterWebServer::eventLogger = nullptr;
HTTPScheduleClient* HunterWebServer::httpClient = nullptr;
MQTTManager* HunterWebServer::mqttManager = nullptr;
ZoneSchedule HunterWebServer::schedules[16] = {}; // Initialize all to default values
int HunterWebServer::activeZones[16] = {}; // All zones start inactive
unsigned long HunterWebServer::zoneStartTimes[16] = {}; // All start times zero
int HunterWebServer::zoneDurations[16] = {}; // All durations zero
char HunterWebServer::zoneLastWatered[49][48] = {};
bool HunterWebServer::zoneLastWateredInitialized = false;
static HunterWebServer* serverInstance = nullptr;

HunterWebServer::HunterWebServer(int port) : server(port) {
    serverInstance = this;

    if (!zoneLastWateredInitialized) {
        for (int i = 0; i < 49; i++) {
            strncpy(zoneLastWatered[i], "Unknown", sizeof(zoneLastWatered[i]) - 1);
            zoneLastWatered[i][sizeof(zoneLastWatered[i]) - 1] = '\0';
        }
        zoneLastWateredInitialized = true;
    }
}

void HunterWebServer::setZoneLastWatered(uint8_t zone, const String& timestamp) {
    if (zone < 1 || zone > 48) return;
    strncpy(zoneLastWatered[zone], timestamp.c_str(), sizeof(zoneLastWatered[zone]) - 1);
    zoneLastWatered[zone][sizeof(zoneLastWatered[zone]) - 1] = '\0';
}

void HunterWebServer::begin() {
    // Main page
    server.on("/", HTTP_GET, handleRoot);
    server.on("/admin", HTTP_GET, handleAdmin);

    // REST API endpoints
    server.on("/api/start-zone", HTTP_GET, handleStartZone);
    server.on("/api/stop-zone", HTTP_GET, handleStopZone);
    server.on("/api/run-program", HTTP_GET, handleRunProgram);
    server.on("/api/time", HTTP_GET, handleGetTime);
    server.on("/api/status", HTTP_GET, handleGetStatus);
    server.on("/api/set-time", HTTP_POST, handleSetTime);
    server.on("/api/sync-ntp", HTTP_GET, handleSyncNTP);
    server.on("/api/config", HTTP_GET, handleGetConfig);
    server.on("/api/config", HTTP_POST, handleSetConfig);
    server.on("/api/reboot", HTTP_POST, handleReboot);

    // Schedule API endpoints
    server.on("/api/schedules", HTTP_GET, handleGetSchedules);
    server.on("/api/schedules", HTTP_POST, handleCreateSchedule);
    server.on("/api/schedules", HTTP_DELETE, handleDeleteSchedule);
    server.on("/api/schedules/active", HTTP_GET, handleGetActiveZones);
    server.on("/api/schedules/ai", HTTP_POST, handleSetAISchedules);
    server.on("/api/schedules/ai", HTTP_DELETE, handleClearAISchedules);
    server.on("/api/schedules/fetch", HTTP_POST, handleFetchSchedules);

    // Device status and control endpoints for Node-RED
    server.on("/api/device/status", HTTP_GET, handleGetDeviceStatus);
    server.on("/api/device/next", HTTP_GET, handleGetNextEvent);
    server.on("/api/device/command", HTTP_POST, handleDeviceCommand);

    // MQTT configuration endpoints
    server.on("/api/mqtt/config", HTTP_GET, handleGetMQTTConfig);
    server.on("/api/mqtt/config", HTTP_POST, handleSetMQTTConfig);

    // Event logging endpoints
    server.on("/api/events", HTTP_GET, handleGetEvents);
    server.on("/api/events", HTTP_DELETE, handleClearEvents);
    server.on("/api/events/stats", HTTP_GET, handleGetEventStats);

    // CORS handler for OPTIONS requests
    server.on("/api/events", HTTP_OPTIONS, []() {
        if (serverInstance) {
            serverInstance->server.sendHeader("Access-Control-Allow-Origin", "*");
            serverInstance->server.sendHeader("Access-Control-Allow-Methods", "GET, DELETE, OPTIONS");
            serverInstance->server.sendHeader("Access-Control-Allow-Headers", "Content-Type");
            serverInstance->server.send(204);
        }
    });

    server.on("/api/events/stats", HTTP_OPTIONS, []() {
        if (serverInstance) {
            serverInstance->server.sendHeader("Access-Control-Allow-Origin", "*");
            serverInstance->server.sendHeader("Access-Control-Allow-Methods", "GET, OPTIONS");
            serverInstance->server.sendHeader("Access-Control-Allow-Headers", "Content-Type");
            serverInstance->server.send(204);
        }
    });

    server.on("/api/schedules/fetch", HTTP_OPTIONS, []() {
        if (serverInstance) {
            serverInstance->server.sendHeader("Access-Control-Allow-Origin", "*");
            serverInstance->server.sendHeader("Access-Control-Allow-Methods", "POST, OPTIONS");
            serverInstance->server.sendHeader("Access-Control-Allow-Headers", "Content-Type");
            serverInstance->server.send(204);
        }
    });

    // 404 handler
    server.onNotFound(handleNotFound);

    server.begin();
    Serial.println("Irrigation ESP32 WebServer started with REST API");
    Serial.print("Build Number: ");
    Serial.println(BUILD_NUMBER);
    Serial.println("Available endpoints:");
    Serial.println("  GET  /                    - Main irrigation control interface");
    Serial.println("  GET  /admin               - Device settings page");
    Serial.println("  GET  /api/start-zone      - Start zone (params: zone, time)");
    Serial.println("  GET  /api/stop-zone       - Stop zone (params: zone)");
    Serial.println("  GET  /api/run-program     - Run program (params: program)");
    Serial.println("  GET  /api/time            - Get current time");
    Serial.println("  GET  /api/status          - Get system status");
    Serial.println("  GET  /api/sync-ntp        - Sync RTC with NTP time");
    Serial.println("  GET  /api/config          - Get system configuration");
    Serial.println("  POST /api/config          - Set system configuration");
    Serial.println("  POST /api/reboot          - Reboot the device");
    Serial.println("  POST /api/set-time        - Set current time");
    Serial.println("  GET  /api/schedules       - Get all schedules");
    Serial.println("  POST /api/schedules       - Create new schedule");
    Serial.println("  DELETE /api/schedules     - Delete manual one-time schedule (param: id)");
    Serial.println("  GET  /api/schedules/active - Get active zones status");
    Serial.println("  POST /api/schedules/ai    - Set AI schedules from Node-RED");
    Serial.println("  DELETE /api/schedules/ai  - Clear AI schedules");
    Serial.println("  POST /api/schedules/fetch - Fetch schedules from server");
    Serial.println("  GET  /api/events          - Get watering event logs");
    Serial.println("  DELETE /api/events        - Clear event logs");
    Serial.println("  GET  /api/events/stats    - Get event statistics");
}

void HunterWebServer::handleRoot() {
    if (serverInstance) {
        serverInstance->server.send(200, "text/html", getMainHTML());
        Serial.println("Served main irrigation control interface");
    }
}

void HunterWebServer::handleAdmin() {
    if (serverInstance) {
        serverInstance->server.send(200, "text/html", getAdminHTML());
        Serial.println("Served device settings interface");
    }
}

void HunterWebServer::handleReboot() {
    if (!serverInstance) return;

    serverInstance->server.send(200, "application/json", "{\"status\":\"success\",\"message\":\"Rebooting device\"}");
    Serial.println("API: Remote reboot requested");
    delay(1000);
    ESP.restart();
}

void HunterWebServer::handleNotFound() {
    if (serverInstance) {
        serverInstance->server.send(404, "text/plain", "Not found");
    }
}

void HunterWebServer::processCommands() {
    server.handleClient();

    // Check zone timers for automatic shutoff
    if (serverInstance) {
        serverInstance->checkZoneTimers();
        serverInstance->checkSchedules();
    }

    // Process any pending commands from web interface
    if (globalFlag > 0) {
        switch (globalFlag) {
            case 1: // Start zone
                Serial.printf("Processing command: Start Zone %d for %d minutes\n", globalZoneID, globalTime);
                HunterStart(globalZoneID, globalTime);
                break;

            case 2: // Stop zone
                Serial.printf("Processing command: Stop Zone %d\n", globalZoneID);
                HunterStop(globalZoneID);
                break;

            case 3: // Run program
                Serial.printf("Processing command: Run Program %d\n", globalProgramID);
                HunterProgram(globalProgramID);
                break;

            default:
                Serial.printf("Unknown command flag: %d\n", globalFlag);
                break;
        }

        // Clear the flag after processing
        clearFlag();
    }
}void HunterWebServer::handleStartZone() {
    if (!serverInstance) return;

    String zone = serverInstance->server.arg("zone");
    String time = serverInstance->server.arg("time");

    if (zone.length() == 0 || time.length() == 0) {
        String jsonError = "{\"status\":\"error\",\"message\":\"Missing zone or time parameter\"}";
        serverInstance->server.send(400, "application/json", jsonError);
        return;
    }

    int zoneNum = zone.toInt();
    int timeMin = time.toInt();

    if (zoneNum < 1 || zoneNum > 48) {
        String jsonError = "{\"status\":\"error\",\"message\":\"Zone must be 1-48\"}";
        serverInstance->server.send(400, "application/json", jsonError);
        return;
    }

    // Check if zone is enabled
    if (configManager && !configManager->isZoneEnabled(zoneNum)) {
        String jsonError = "{\"status\":\"error\",\"message\":\"Zone " + String(zoneNum) + " is not enabled. Maximum enabled zones: " + String(configManager->getMaxEnabledZones()) + "\"}";
        serverInstance->server.send(403, "application/json", jsonError);
        return;
    }

    if (timeMin < 1 || timeMin > 240) {
        String jsonError = "{\"status\":\"error\",\"message\":\"Time must be 1-240 minutes\"}";
        serverInstance->server.send(400, "application/json", jsonError);
        return;
    }

    // Use ScheduleManager if available, otherwise fallback to old method
    if (scheduleManager) {
        // Log manual event start
        uint32_t eventId = 0;
        if (eventLogger) {
            eventId = eventLogger->logEventStart(zoneNum, timeMin, EventType::MANUAL, 0);
        }

        auto result = scheduleManager->startZoneManual(zoneNum, timeMin);

        if (result.hasConflict && result.stoppedZone == 0) {
            String jsonError = "{\"status\":\"error\",\"message\":\"" + result.message + "\"}";
            serverInstance->server.send(409, "application/json", jsonError);
            return;
        }

        String message = "Zone " + String(zoneNum) + " started for " + String(timeMin) + " minutes";
        if (result.hasConflict && result.stoppedZone > 0) {
            message += " (stopped zone " + String(result.stoppedZone) + " to resolve conflict)";
        }
        if (eventId > 0) {
            message += " [Event ID: " + String(eventId) + "]";
        }

        String jsonResponse = "{\"status\":\"success\",\"message\":\"" + message + "\",\"zone\":" + String(zoneNum) + ",\"duration_minutes\":" + String(timeMin);
        if (result.stoppedZone > 0) {
            jsonResponse += ",\"stopped_zone\":" + String(result.stoppedZone);
        }
        if (eventId > 0) {
            jsonResponse += ",\"event_id\":" + String(eventId);
        }
        jsonResponse += "}";

        serverInstance->server.send(200, "application/json", jsonResponse);
        Serial.println("API: " + message);
        return;
    }

    // Fallback to old method if ScheduleManager not available
    // Set global variables for main loop to process
    globalZoneID = zoneNum;
    globalTime = timeMin;
    globalFlag = 1; // Flag for start zone command

    // Start the zone timer
    if (serverInstance) {
        serverInstance->startZoneTimer(zoneNum, timeMin);
    }

    // Turn on pump
    digitalWrite(PUMP_PIN, HIGH);

    String jsonResponse = "{\"status\":\"success\",\"message\":\"Zone " + String(zoneNum) + " started for " + String(timeMin) + " minutes\",\"zone\":" + String(zoneNum) + ",\"duration_minutes\":" + String(timeMin) + "}";
    serverInstance->server.send(200, "application/json", jsonResponse);

    Serial.println("API: Zone " + String(zoneNum) + " started for " + String(timeMin) + " minutes");
}

void HunterWebServer::handleStopZone() {
    if (!serverInstance) return;

    String zone = serverInstance->server.arg("zone");

    if (zone.length() == 0) {
        String jsonError = "{\"status\":\"error\",\"message\":\"Missing zone parameter\"}";
        serverInstance->server.send(400, "application/json", jsonError);
        return;
    }

    int zoneNum = zone.toInt();

    if (zoneNum < 1 || zoneNum > 48) {
        String jsonError = "{\"status\":\"error\",\"message\":\"Zone must be 1-48\"}";
        serverInstance->server.send(400, "application/json", jsonError);
        return;
    }

    // Check if zone is enabled
    if (configManager && !configManager->isZoneEnabled(zoneNum)) {
        String jsonError = "{\"status\":\"error\",\"message\":\"Zone " + String(zoneNum) + " is not enabled. Maximum enabled zones: " + String(configManager->getMaxEnabledZones()) + "\"}";
        serverInstance->server.send(403, "application/json", jsonError);
        return;
    }

    // Use ScheduleManager if available, otherwise fallback to old method
    if (scheduleManager) {
        bool success = scheduleManager->stopZone(zoneNum);

        if (success) {
            // Log event completion (interrupted since stopped manually)
            if (eventLogger) {
                eventLogger->logEventEnd(0, false); // false = interrupted
            }

            String jsonResponse = "{\"status\":\"success\",\"message\":\"Zone " + String(zoneNum) + " stopped\",\"zone\":" + String(zoneNum) + "}";
            serverInstance->server.send(200, "application/json", jsonResponse);
            Serial.println("API: Zone " + String(zoneNum) + " stopped");
        } else {
            String jsonError = "{\"status\":\"error\",\"message\":\"Zone " + String(zoneNum) + " was not running\"}";
            serverInstance->server.send(404, "application/json", jsonError);
        }
        return;
    }

    // Fallback to old method if ScheduleManager not available
    // Set global variables for main loop to process
    globalZoneID = zoneNum;
    globalTime = 0; // 0 time means stop
    globalFlag = 2; // Flag for stop zone command

    // Stop the zone timer
    if (serverInstance) {
        serverInstance->stopZoneTimer(zoneNum);
    }

    // Check if all zones are stopped, if so turn off pump
    bool anyZoneActive = false;
    for (int i = 0; i < 16; i++) {
        if (activeZones[i] > 0) {
            anyZoneActive = true;
            break;
        }
    }
    if (!anyZoneActive) {
        digitalWrite(PUMP_PIN, LOW);
    }

    String jsonResponse = "{\"status\":\"success\",\"message\":\"Zone " + String(zoneNum) + " stopped\",\"zone\":" + String(zoneNum) + "}";
    serverInstance->server.send(200, "application/json", jsonResponse);

    Serial.println("API: Zone " + String(zoneNum) + " stopped");
}

void HunterWebServer::handleRunProgram() {
    if (!serverInstance) return;

    String program = serverInstance->server.arg("program");

    if (program.length() == 0) {
        serverInstance->server.send(400, "text/plain", "ERROR: Missing program parameter");
        return;
    }

    int progNum = program.toInt();

    if (progNum < 1 || progNum > 4) {
        serverInstance->server.send(400, "text/plain", "ERROR: Program must be 1-4");
        return;
    }

    // Set global variables for main loop to process
    globalProgramID = progNum;
    globalFlag = 3; // Flag for run program command

    // Turn on pump for program
    digitalWrite(PUMP_PIN, HIGH);

    String response = "Program " + String(progNum) + " started";
    serverInstance->server.send(200, "text/plain", response);

    Serial.println("API: " + response);
}

void HunterWebServer::handleGetTime() {
    if (!serverInstance) return;

    if (configManager) {
        String localTime = configManager->getLocalTimeString();
        String jsonResponse = "{\"status\":\"success\",\"time\":\"" + localTime + "\"}";
        serverInstance->server.send(200, "application/json", jsonResponse);
    } else if (rtcModule) {
        String currentTime = rtcModule->getDateTimeString();
        String jsonResponse = "{\"status\":\"success\",\"time\":\"" + currentTime + " (UTC)\"}";
        serverInstance->server.send(200, "application/json", jsonResponse);
    } else {
        String jsonError = "{\"status\":\"error\",\"message\":\"RTC module not available\"}";
        serverInstance->server.send(500, "application/json", jsonError);
    }
}

void HunterWebServer::handleGetStatus() {
    if (!serverInstance) return;

    String jsonResponse = "{";
    jsonResponse += "\"status\":\"success\",";
    jsonResponse += "\"system\":{";
    jsonResponse += "\"build_number\":" + String(BUILD_NUMBER) + ",";
    if (configManager) {
        jsonResponse += "\"device_id\":\"" + configManager->getDeviceId() + "\",";
    }
    jsonResponse += "\"free_heap\":" + String(ESP.getFreeHeap()) + ",";
    jsonResponse += "\"uptime_seconds\":" + String(millis() / 1000) + ",";
    jsonResponse += "\"wifi_rssi\":" + String(WiFi.RSSI()) + ",";
    jsonResponse += "\"ip_address\":\"" + WiFi.localIP().toString() + "\",";
    jsonResponse += "\"mac_address\":\"" + WiFi.macAddress() + "\"";
    jsonResponse += "},";

    // Pump status
    jsonResponse += "\"pump\":{";
    jsonResponse += "\"status\":\"" + String(digitalRead(PUMP_PIN) ? "ON" : "OFF") + "\"";
    jsonResponse += "},";

    // RTC status
    jsonResponse += "\"rtc\":{";
    if (rtcModule) {
        jsonResponse += "\"status\":\"connected\",";
        if (configManager) {
            String localTime = configManager->getLocalTimeString();
            jsonResponse += "\"local_time\":\"" + localTime + "\"";
        } else {
            String utcTime = rtcModule->getDateTimeString();
            jsonResponse += "\"utc_time\":\"" + utcTime + "\"";
        }
    } else {
        jsonResponse += "\"status\":\"not_available\"";
    }
    jsonResponse += "},";

    // MQTT status
    jsonResponse += "\"mqtt\":{";
    if (mqttManager && configManager) {
        bool connected = mqttManager->isClientConnected();
        jsonResponse += "\"status\":\"" + String(connected ? "connected" : "disconnected") + "\",";
        unsigned long lastPublish = mqttManager->getLastPublishTime();
        if (lastPublish > 0) {
            unsigned long secondsAgo = (millis() - lastPublish) / 1000;
            jsonResponse += "\"last_device_config_sent\":\"" + String(secondsAgo) + " seconds ago\",";
        } else {
            jsonResponse += "\"last_device_config_sent\":\"never\",";
        }
        jsonResponse += "\"mqtt_enabled\":" + String(configManager->isMQTTEnabled() ? "true" : "false") + ",";
        jsonResponse += "\"mqtt_broker\":\"" + configManager->getMQTTBroker() + "\",";
        jsonResponse += "\"mqtt_port\":" + String(configManager->getMQTTPort()) + ",";
        jsonResponse += "\"mqtt_topic_prefix\":\"" + configManager->getMQTTTopicPrefix() + "\"";
    } else {
        jsonResponse += "\"status\":\"not_configured\"";
    }
    jsonResponse += "}";

    // Zone details (from server /api/zonedetails), if available
    if (httpClient) {
        jsonResponse += ",\"zonedetails\":" + httpClient->getZoneDetailsJSON();
    }

    // Volatile last-watered per zone (since boot)
    jsonResponse += ",\"zone_last_watered\":{";
    for (int z = 1; z <= 12; z++) {
        if (z > 1) jsonResponse += ",";
        jsonResponse += "\"" + String(z) + "\":\"" + String(zoneLastWatered[z]) + "\"";
    }
    jsonResponse += "}";

    jsonResponse += "}";

    serverInstance->server.send(200, "application/json", jsonResponse);
}

void HunterWebServer::handleSetTime() {
    if (!serverInstance) return;

    // This would typically parse JSON body for time setting
    // For now, just acknowledge the request
    String response = "Time setting not yet implemented via web interface";
    serverInstance->server.send(501, "text/plain", response);
}

void HunterWebServer::handleSyncNTP() {
    if (!serverInstance) return;

    if (!rtcModule) {
        String jsonError = "{\"status\":\"error\",\"message\":\"RTC module not available\"}";
        serverInstance->server.send(500, "application/json", jsonError);
        return;
    }

    if (WiFi.status() != WL_CONNECTED) {
        String jsonError = "{\"status\":\"error\",\"message\":\"WiFi not connected\"}";
        serverInstance->server.send(500, "application/json", jsonError);
        return;
    }

    Serial.println("API: Manual NTP sync requested");

    // Use configuration manager settings if available
    if (configManager) {
        bool success = rtcModule->syncWithNTP(
            configManager->getNTPServer1().c_str(),
            configManager->getNTPServer2().c_str(),
            configManager->getTimezoneOffset()
        );

        if (success) {
            String localTime = configManager->getLocalTimeString();
            String jsonResponse = "{\"status\":\"success\",\"message\":\"RTC synchronized with NTP time\",\"local_time\":\"" + localTime + "\"}";
            serverInstance->server.send(200, "application/json", jsonResponse);
            Serial.println("API: NTP sync successful with configured timezone");
        } else {
            String jsonError = "{\"status\":\"error\",\"message\":\"Failed to synchronize with NTP servers\"}";
            serverInstance->server.send(500, "application/json", jsonError);
            Serial.println("API: NTP sync failed");
        }
    } else {
        // Fallback to default NTP sync
        if (rtcModule->syncWithNTP()) {
            String utcTime = rtcModule->getDateTimeString();
            String jsonResponse = "{\"status\":\"success\",\"message\":\"RTC synchronized with NTP time\",\"utc_time\":\"" + utcTime + "\"}";
            serverInstance->server.send(200, "application/json", jsonResponse);
            Serial.println("API: NTP sync successful");
        } else {
            String jsonError = "{\"status\":\"error\",\"message\":\"Failed to synchronize with NTP servers\"}";
            serverInstance->server.send(500, "application/json", jsonError);
            Serial.println("API: NTP sync failed");
        }
    }
}

void HunterWebServer::handleGetConfig() {
    if (!serverInstance) return;

    if (!configManager) {
        String jsonError = "{\"status\":\"error\",\"message\":\"Configuration manager not available\"}";
        serverInstance->server.send(500, "application/json", jsonError);
        return;
    }

    String configJSON = configManager->getConfigJSON();
    serverInstance->server.send(200, "application/json", configJSON);
    Serial.println("API: Configuration retrieved");
}

void HunterWebServer::handleSetConfig() {
    if (!serverInstance) return;

    if (!configManager) {
        String jsonError = "{\"status\":\"error\",\"message\":\"Configuration manager not available\"}";
        serverInstance->server.send(500, "application/json", jsonError);
        return;
    }

    // Check if request has JSON body (check both header and presence of body)
    bool hasJsonBody = false;
    if (serverInstance->server.hasArg("plain")) {
        // Has body - check if Content-Type indicates JSON, or assume JSON if body looks like JSON
        String contentType = serverInstance->server.hasHeader("Content-Type") ?
                           serverInstance->server.header("Content-Type") : "";
        hasJsonBody = (contentType.indexOf("application/json") >= 0) ||
                      (serverInstance->server.arg("plain").startsWith("{"));
    }

    Serial.println("API: Config update request");
    Serial.println("  Has JSON body: " + String(hasJsonBody ? "yes" : "no"));
    Serial.println("  Has 'plain' arg: " + String(serverInstance->server.hasArg("plain") ? "yes" : "no"));

    // Parse JSON once if present
    JsonDocument doc;
    DeserializationError jsonError;
    if (hasJsonBody && serverInstance->server.hasArg("plain")) {
        String body = serverInstance->server.arg("plain");
        Serial.println("  Body length: " + String(body.length()));
        Serial.println("  Body: " + body);
        jsonError = deserializeJson(doc, body);
        if (jsonError) {
            Serial.println("  JSON parse error: " + String(jsonError.c_str()));
        } else {
            Serial.println("  JSON parsed successfully");
        }
    }

    // Parse URL parameters or JSON body for configuration updates
    String response = "Configuration updated:\n";
    bool configChanged = false;

    // Helper lambda to get parameter from URL or JSON
    auto getParam = [&](const char* key) -> String {
        if (hasJsonBody && !jsonError) {
            // Use parsed JSON document
            if (doc[key].is<const char*>()) {
                return String(doc[key].as<const char*>());
            } else if (doc[key].is<bool>()) {
                return doc[key].as<bool>() ? "true" : "false";
            } else if (doc[key].is<int>()) {
                return String(doc[key].as<int>());
            }
            return "";
        } else {
            // Parse URL parameters
            return serverInstance->server.hasArg(key) ? serverInstance->server.arg(key) : "";
        }
    };

    // Timezone settings
    String timezoneStr = getParam("timezone");
    if (timezoneStr.length() > 0) {
        float timezoneFloat = timezoneStr.toFloat();
        int timezoneHalfHours = (int)(timezoneFloat * 2);  // Convert to half-hour increments
        if (timezoneHalfHours >= -24 && timezoneHalfHours <= 28) {
            configManager->setTimezoneOffset(timezoneHalfHours);
            int hours = timezoneHalfHours / 2;
            int minutes = (timezoneHalfHours % 2) * 30;
            response += "- Timezone: UTC" + String(hours >= 0 ? "+" : "") + String(hours) + ":" +
                       (minutes < 10 ? "0" : "") + String(minutes) + "\n";
            configChanged = true;
        }
    }

    String daylightStr = getParam("daylight_saving");
    if (daylightStr.length() > 0) {
        bool dst = (daylightStr == "true");
        configManager->setDaylightSaving(dst);
        response += "- Daylight Saving: " + String(dst ? "Enabled" : "Disabled") + "\n";
        configChanged = true;
    }

    // NTP settings
    String ntpServer1Str = getParam("ntp_server1");
    if (ntpServer1Str.length() > 0) {
        String server2 = getParam("ntp_server2");
        if (server2.length() == 0) server2 = "time.nist.gov";
        configManager->setNTPServers(ntpServer1Str, server2);
        response += "- NTP Servers: " + ntpServer1Str + ", " + server2 + "\n";
        configChanged = true;
    }

    String autoNtpStr = getParam("auto_ntp");
    if (autoNtpStr.length() > 0) {
        bool autoNTP = (autoNtpStr == "true");
        configManager->setAutoNTPSync(autoNTP);
        response += "- Auto NTP Sync: " + String(autoNTP ? "Enabled" : "Disabled") + "\n";
        configChanged = true;
    }

    String syncIntervalStr = getParam("sync_interval");
    if (syncIntervalStr.length() > 0) {
        int interval = syncIntervalStr.toInt();
        if (interval > 0 && interval <= 168) {
            configManager->setSyncInterval(interval);
            response += "- Sync Interval: " + String(interval) + " hours\n";
            configChanged = true;
        }
    }

    // MQTT settings
    String mqttEnabledStr = getParam("mqtt_enabled");
    if (mqttEnabledStr.length() > 0) {
        bool enabled = (mqttEnabledStr == "true");
        configManager->setMQTTEnabled(enabled);
        response += "- MQTT Enabled: " + String(enabled ? "Yes" : "No") + "\n";
        configChanged = true;
    }

    String mqttBrokerStr = getParam("mqtt_broker");
    if (mqttBrokerStr.length() > 0) {
        configManager->setMQTTBroker(mqttBrokerStr);
        response += "- MQTT Broker: " + mqttBrokerStr + "\n";
        configChanged = true;
    }

    String mqttPortStr = getParam("mqtt_port");
    if (mqttPortStr.length() > 0) {
        int port = mqttPortStr.toInt();
        if (port > 0 && port <= 65535) {
            configManager->setMQTTPort(port);
            response += "- MQTT Port: " + String(port) + "\n";
            configChanged = true;
        }
    }

    String mqttUsernameStr = getParam("mqtt_username");
    if (mqttUsernameStr.length() > 0) {
        configManager->setMQTTUsername(mqttUsernameStr);
        response += "- MQTT Username: " + mqttUsernameStr + "\n";
        configChanged = true;
    }

    String clearMqttPasswordStr = getParam("clear_mqtt_password");
    String mqttPasswordStr = getParam("mqtt_password");
    if (clearMqttPasswordStr == "true") {
        configManager->setMQTTPassword("");
        response += "- MQTT Password: cleared\n";
        configChanged = true;
    } else if (mqttPasswordStr.length() > 0) {
        configManager->setMQTTPassword(mqttPasswordStr);
        response += "- MQTT Password: ***\n";
        configChanged = true;
    }

    String mqttTopicPrefixStr = getParam("mqtt_topic_prefix");
    if (mqttTopicPrefixStr.length() > 0) {
        configManager->setMQTTTopicPrefix(mqttTopicPrefixStr);
        response += "- MQTT Topic Prefix: " + mqttTopicPrefixStr + "\n";
        configChanged = true;
    }

    String mqttRetainStr = getParam("mqtt_retain");
    if (mqttRetainStr.length() > 0) {
        bool retain = (mqttRetainStr == "true");
        configManager->setMQTTRetainMessages(retain);
        response += "- MQTT Retain Messages: " + String(retain ? "Yes" : "No") + "\n";
        configChanged = true;
    }

    String mqttKeepAliveStr = getParam("mqtt_keep_alive");
    if (mqttKeepAliveStr.length() > 0) {
        int keepAlive = mqttKeepAliveStr.toInt();
        if (keepAlive > 0 && keepAlive <= 300) {
            configManager->setMQTTKeepAlive(keepAlive);
            response += "- MQTT Keep Alive: " + String(keepAlive) + " seconds\n";
            configChanged = true;
        }
    }

    // Server settings
    String serverEnabledStr = getParam("server_enabled");
    if (serverEnabledStr.length() > 0) {
        bool enabled = (serverEnabledStr == "true");
        configManager->setServerEnabled(enabled);
        response += "- Server Enabled: " + String(enabled ? "Yes" : "No") + "\n";
        configChanged = true;
    }

    String serverUrlStr = getParam("server_url");
    if (serverUrlStr.length() > 0) {
        configManager->setServerUrl(serverUrlStr);
        response += "- Server URL: " + serverUrlStr + "\n";
        configChanged = true;
    }

    String deviceIdStr = getParam("device_id");
    if (deviceIdStr.length() > 0) {
        configManager->setDeviceId(deviceIdStr);
        response += "- Device ID: " + deviceIdStr + "\n";
        configChanged = true;
    }

    String serverRetryIntervalStr = getParam("server_retry_interval");
    if (serverRetryIntervalStr.length() > 0) {
        int interval = serverRetryIntervalStr.toInt();
        if (interval > 0 && interval <= 86400) {
            configManager->setServerRetryInterval(interval);
            response += "- Server Retry Interval: " + String(interval) + " seconds\n";
            configChanged = true;
        }
    }

    String serverMaxRetriesStr = getParam("server_max_retries");
    if (serverMaxRetriesStr.length() > 0) {
        int retries = serverMaxRetriesStr.toInt();
        if (retries > 0 && retries <= 100) {
            configManager->setServerMaxRetries(retries);
            response += "- Server Max Retries: " + String(retries) + "\n";
            configChanged = true;
        }
    }

    String scheduleFetchHourStr = getParam("schedule_fetch_hour");
    if (scheduleFetchHourStr.length() > 0) {
        int hour = scheduleFetchHourStr.toInt();
        if (hour >= 0 && hour <= 23) {
            configManager->setScheduleFetchHour(hour);
            response += "- Schedule Fetch Hour: " + String(hour) + "\n";
            configChanged = true;
        }
    }

    String scheduleFetchMinuteStr = getParam("schedule_fetch_minute");
    if (scheduleFetchMinuteStr.length() > 0) {
        int minute = scheduleFetchMinuteStr.toInt();
        if (minute >= 0 && minute <= 59) {
            configManager->setScheduleFetchMinute(minute);
            response += "- Schedule Fetch Minute: " + String(minute) + "\n";
            configChanged = true;
        }
    }

    String scheduleFetchDaysStr = getParam("schedule_fetch_days");
    if (scheduleFetchDaysStr.length() > 0) {
        int days = scheduleFetchDaysStr.toInt();
        if (days >= 1 && days <= 5) {
            configManager->setScheduleFetchDays(days);
            response += "- Schedule Fetch Days: " + String(days) + "\n";
            configChanged = true;
        }
    }

    // Irrigation settings
    String schedulingStr = getParam("scheduling");
    if (schedulingStr.length() > 0) {
        bool enabled = (schedulingStr == "true");
        configManager->setSchedulingEnabled(enabled);
        response += "- Scheduling: " + String(enabled ? "Enabled" : "Disabled") + "\n";
        configChanged = true;
    }

    String maxRuntimeStr = getParam("max_runtime");
    if (maxRuntimeStr.length() > 0) {
        int maxRuntime = maxRuntimeStr.toInt();
        if (maxRuntime > 0 && maxRuntime <= 1440) {
            configManager->setMaxZoneRunTime(maxRuntime);
            response += "- Max Zone Runtime: " + String(maxRuntime) + " minutes\n";
            configChanged = true;
        }
    }

    String maxZonesStr = getParam("max_enabled_zones");
    if (maxZonesStr.length() > 0) {
        int maxZones = maxZonesStr.toInt();
        if (maxZones >= 1 && maxZones <= 16) {
            configManager->setMaxEnabledZones(maxZones);
            response += "- Max Enabled Zones: " + String(maxZones) + "\n";
            configChanged = true;
        }
    }

    String pumpSafetyStr = getParam("pump_safety");
    if (pumpSafetyStr.length() > 0) {
        bool pumpSafety = (pumpSafetyStr == "true");
        configManager->setPumpSafetyMode(pumpSafety);
        response += "- Pump Safety Mode: " + String(pumpSafety ? "Enabled" : "Disabled") + "\n";
        configChanged = true;
    }

    if (configChanged) {
        if (configManager->saveConfig()) {
            String jsonResponse = "{\"status\":\"success\",\"message\":\"Configuration updated successfully\",\"config\":" + configManager->getConfigJSON() + "}";
            serverInstance->server.send(200, "application/json", jsonResponse);
            Serial.println("API: Configuration updated and saved");
        } else {
            String jsonError = "{\"status\":\"error\",\"message\":\"Failed to save configuration\"}";
            serverInstance->server.send(500, "application/json", jsonError);
            Serial.println("API: Configuration update failed - save error");
        }
    } else {
        String jsonError = "{\"status\":\"error\",\"message\":\"No valid configuration parameters provided\"}";
        serverInstance->server.send(400, "application/json", jsonError);
    }
}

// Zone timer management methods
void HunterWebServer::startZoneTimer(int zone, int duration) {
    if (zone < 1 || zone > 16) return;

    int index = zone - 1;
    activeZones[index] = zone;
    zoneStartTimes[index] = millis();
    zoneDurations[index] = duration * 60 * 1000; // Convert minutes to milliseconds

    Serial.printf("Zone %d timer started for %d minutes\n", zone, duration);
}

void HunterWebServer::stopZoneTimer(int zone) {
    if (zone < 1 || zone > 16) return;

    int index = zone - 1;
    activeZones[index] = 0;
    zoneStartTimes[index] = 0;
    zoneDurations[index] = 0;

    Serial.printf("Zone %d timer stopped\n", zone);
}

bool HunterWebServer::isZoneActive(int zone) {
    if (zone < 1 || zone > 16) return false;
    return activeZones[zone - 1] > 0;
}

void HunterWebServer::checkZoneTimers() {
    unsigned long currentTime = millis();
    bool anyZoneActive = false;

    for (int i = 0; i < 16; i++) {
        if (activeZones[i] > 0) {
            // Check if this zone has exceeded its duration
            if (currentTime - zoneStartTimes[i] >= zoneDurations[i]) {
                int zone = i + 1;
                Serial.printf("Zone %d timer expired, stopping zone\n", zone);

                // Stop the zone
                HunterStop(zone);
                stopZoneTimer(zone);
            } else {
                anyZoneActive = true;
            }
        }
    }

    // Turn off pump if no zones are active
    if (!anyZoneActive && digitalRead(PUMP_PIN) == HIGH) {
        digitalWrite(PUMP_PIN, LOW);
        Serial.println("All zones stopped, pump turned off");
    }
}

// Scheduling system methods
void HunterWebServer::addSchedule(int zone, int hour, int minute, int duration) {
    if (zone < 1 || zone > 16) return;

    int index = zone - 1;
    schedules[index].zoneNumber = zone;
    schedules[index].hour = hour;
    schedules[index].minute = minute;
    schedules[index].duration = duration;
    schedules[index].enabled = true;
    schedules[index].isActive = false;

    Serial.printf("Schedule added for Zone %d at %02d:%02d for %d minutes\n", zone, hour, minute, duration);
}

void HunterWebServer::removeSchedule(int zone) {
    if (zone < 1 || zone > 16) return;

    int index = zone - 1;
    schedules[index] = {}; // Reset to default values

    Serial.printf("Schedule removed for Zone %d\n", zone);
}

void HunterWebServer::enableSchedule(int zone, bool enabled) {
    if (zone < 1 || zone > 16) return;

    int index = zone - 1;
    schedules[index].enabled = enabled;

    Serial.printf("Zone %d schedule %s\n", zone, enabled ? "enabled" : "disabled");
}

void HunterWebServer::checkSchedules() {
    if (!rtcModule || !rtcModule->isRunning()) return;

    DateTime now = rtcModule->getCurrentTime();
    int currentHour = now.hour();
    int currentMinute = now.minute();

    for (int i = 0; i < 16; i++) {
        ZoneSchedule &schedule = schedules[i];

        if (schedule.enabled && schedule.zoneNumber > 0) {
            // Check if it's time to start this zone
            if (currentHour == schedule.hour && currentMinute == schedule.minute && !schedule.isActive) {
                // Start the zone
                int zone = schedule.zoneNumber;
                Serial.printf("Schedule triggered: Starting Zone %d for %d minutes\n", zone, schedule.duration);

                startZoneTimer(zone, schedule.duration);
                HunterStart(zone, schedule.duration);

                schedule.isActive = true;
                schedule.startTime = millis();
            }

            // Reset the active flag after the minute has passed to allow for next day
            if (schedule.isActive && (currentHour != schedule.hour || currentMinute != schedule.minute)) {
                schedule.isActive = false;
            }
        }
    }
}

// ===== SCHEDULE API ENDPOINTS =====

void HunterWebServer::handleGetSchedules() {
    if (!serverInstance) return;

    // Add CORS headers
    serverInstance->server.sendHeader("Access-Control-Allow-Origin", "*");
    serverInstance->server.sendHeader("Access-Control-Allow-Methods", "GET, OPTIONS");
    serverInstance->server.sendHeader("Access-Control-Allow-Headers", "Content-Type");

    if (!scheduleManager) {
        String jsonError = "{\"status\":\"error\",\"message\":\"Schedule manager not available\"}";
        serverInstance->server.send(500, "application/json", jsonError);
        return;
    }

    String jsonResponse = scheduleManager->getSchedulesJSON();
    serverInstance->server.send(200, "application/json", jsonResponse);
}

void HunterWebServer::handleCreateSchedule() {
    if (!serverInstance) return;

    if (!scheduleManager) {
        String jsonError = "{\"status\":\"error\",\"message\":\"Schedule manager not available\"}";
        serverInstance->server.send(500, "application/json", jsonError);
        return;
    }

    if (serverInstance->server.hasArg("datetime")) {
        if (!serverInstance->server.hasArg("zone") || !serverInstance->server.hasArg("duration")) {
            serverInstance->server.send(400, "application/json",
                                        "{\"status\":\"error\",\"message\":\"Zone, date/time, and duration are required\"}");
            return;
        }

        String dateTimeValue = serverInstance->server.arg("datetime");
        bool validFormat = dateTimeValue.length() == 16 &&
                           dateTimeValue[4] == '-' && dateTimeValue[7] == '-' &&
                           dateTimeValue[10] == 'T' && dateTimeValue[13] == ':';
        for (uint8_t i = 0; validFormat && i < dateTimeValue.length(); i++) {
            if (i == 4 || i == 7 || i == 10 || i == 13) continue;
            validFormat = dateTimeValue[i] >= '0' && dateTimeValue[i] <= '9';
        }
        if (!validFormat) {
            serverInstance->server.send(400, "application/json",
                                        "{\"status\":\"error\",\"message\":\"Date/time must use YYYY-MM-DDTHH:MM format\"}");
            return;
        }

        int year, month, day, hour, minute;
        if (sscanf(dateTimeValue.c_str(), "%4d-%2d-%2dT%2d:%2d",
                   &year, &month, &day, &hour, &minute) != 5) {
            serverInstance->server.send(400, "application/json",
                                        "{\"status\":\"error\",\"message\":\"Invalid date/time\"}");
            return;
        }

        int zoneValue = serverInstance->server.arg("zone").toInt();
        int durationValue = serverInstance->server.arg("duration").toInt();
        DateTime localDateTime(year, month, day, hour, minute, 0);
        if (zoneValue < 1 || zoneValue > 16 || durationValue < 1 || durationValue > 1440 ||
            !localDateTime.isValid() || localDateTime.year() != year ||
            localDateTime.month() != month || localDateTime.day() != day ||
            localDateTime.hour() != hour || localDateTime.minute() != minute) {
            serverInstance->server.send(400, "application/json",
                                        "{\"status\":\"error\",\"message\":\"Invalid zone, date/time, or duration\"}");
            return;
        }

        String errorMessage;
        bool hasConflict = false;
        uint8_t scheduleId = scheduleManager->addOneTimeSchedule(
            zoneValue, localDateTime, durationValue, errorMessage, hasConflict);
        if (scheduleId > 0) {
            String jsonResponse = "{\"status\":\"success\",\"message\":\"Schedule created\",\"schedule_id\":" +
                                  String(scheduleId) + "}";
            serverInstance->server.send(201, "application/json", jsonResponse);
        } else {
            JsonDocument errorDocument;
            errorDocument["status"] = "error";
            errorDocument["message"] = errorMessage;
            String jsonError;
            serializeJson(errorDocument, jsonError);
            serverInstance->server.send(hasConflict ? 409 : 400, "application/json", jsonError);
        }
        return;
    }

    // Parse URL parameters for basic schedule creation
    if (!serverInstance->server.hasArg("zone") || !serverInstance->server.hasArg("hour") ||
        !serverInstance->server.hasArg("minute") || !serverInstance->server.hasArg("duration")) {
        String jsonError = "{\"status\":\"error\",\"message\":\"Missing required parameters: zone, hour, minute, duration\"}";
        serverInstance->server.send(400, "application/json", jsonError);
        return;
    }

    uint8_t zone = serverInstance->server.arg("zone").toInt();
    uint8_t hour = serverInstance->server.arg("hour").toInt();
    uint8_t minute = serverInstance->server.arg("minute").toInt();
    uint16_t duration = serverInstance->server.arg("duration").toInt();
    uint8_t dayMask = serverInstance->server.hasArg("days") ? serverInstance->server.arg("days").toInt() : 0b1111111; // Default: every day

    if (zone < 1 || zone > 16 || hour > 23 || minute > 59 || duration < 1 || duration > 1440) {
        String jsonError = "{\"status\":\"error\",\"message\":\"Invalid parameter values\"}";
        serverInstance->server.send(400, "application/json", jsonError);
        return;
    }

    uint8_t scheduleId = scheduleManager->addBasicSchedule(zone, dayMask, hour, minute, duration);

    if (scheduleId > 0) {
        String jsonResponse = "{\"status\":\"success\",\"message\":\"Schedule created\",\"schedule_id\":" + String(scheduleId) + "}";
        serverInstance->server.send(201, "application/json", jsonResponse);
    } else {
        String jsonError = "{\"status\":\"error\",\"message\":\"Failed to create schedule\"}";
        serverInstance->server.send(500, "application/json", jsonError);
    }
}

void HunterWebServer::handleGetActiveZones() {
    if (!serverInstance) return;

    if (!scheduleManager) {
        String jsonError = "{\"status\":\"error\",\"message\":\"Schedule manager not available\"}";
        serverInstance->server.send(500, "application/json", jsonError);
        return;
    }

    String jsonResponse = scheduleManager->getActiveZonesJSON();
    serverInstance->server.send(200, "application/json", jsonResponse);
}

void HunterWebServer::handleSetAISchedules() {
    if (!serverInstance) return;

    if (!scheduleManager) {
        String jsonError = "{\"status\":\"error\",\"message\":\"Schedule manager not available\"}";
        serverInstance->server.send(500, "application/json", jsonError);
        return;
    }

    // Get JSON body from Node-RED
    String body = serverInstance->server.arg("plain");

    if (body.length() == 0) {
        String jsonError = "{\"status\":\"error\",\"message\":\"Empty request body\"}";
        serverInstance->server.send(400, "application/json", jsonError);
        return;
    }

    // Process AI schedules batch
    bool success = scheduleManager->setAIScheduleBatch(body);

    if (success) {
        String jsonResponse = "{\"status\":\"success\",\"message\":\"AI schedules updated\"}";
        serverInstance->server.send(200, "application/json", jsonResponse);
        Serial.println("API: AI schedules updated from Node-RED");
    } else {
        String jsonError = "{\"status\":\"error\",\"message\":\"Failed to process AI schedules\"}";
        serverInstance->server.send(500, "application/json", jsonError);
    }
}

void HunterWebServer::handleClearAISchedules() {
    if (!serverInstance) return;

    if (!scheduleManager) {
        String jsonError = "{\"status\":\"error\",\"message\":\"Schedule manager not available\"}";
        serverInstance->server.send(500, "application/json", jsonError);
        return;
    }

    scheduleManager->clearAISchedules();
    String jsonResponse = "{\"status\":\"success\",\"message\":\"AI schedules cleared\"}";
    serverInstance->server.send(200, "application/json", jsonResponse);
    Serial.println("API: AI schedules cleared");
}

void HunterWebServer::handleUpdateSchedule() {
    // Implementation for updating individual schedules
    String jsonError = "{\"status\":\"error\",\"message\":\"Update schedule endpoint not implemented yet\"}";
    serverInstance->server.send(501, "application/json", jsonError);
}

void HunterWebServer::handleDeleteSchedule() {
    if (!serverInstance) return;

    if (!scheduleManager) {
        serverInstance->server.send(500, "application/json",
                                    "{\"status\":\"error\",\"message\":\"Schedule manager not available\"}");
        return;
    }

    if (!serverInstance->server.hasArg("id")) {
        serverInstance->server.send(400, "application/json",
                                    "{\"status\":\"error\",\"message\":\"Schedule id is required\"}");
        return;
    }

    String idValue = serverInstance->server.arg("id");
    bool validId = idValue.length() > 0 && idValue.length() <= 3;
    for (uint8_t i = 0; validId && i < idValue.length(); i++) {
        validId = idValue[i] >= '0' && idValue[i] <= '9';
    }

    int id = validId ? idValue.toInt() : 0;
    if (id < 1 || id > 255) {
        serverInstance->server.send(400, "application/json",
                                    "{\"status\":\"error\",\"message\":\"Invalid schedule id\"}");
        return;
    }

    if (!scheduleManager->removeManualOneTimeSchedule(id)) {
        serverInstance->server.send(404, "application/json",
                                    "{\"status\":\"error\",\"message\":\"Manual one-time watering task not found\"}");
        return;
    }

    serverInstance->server.send(200, "application/json",
                                "{\"status\":\"success\",\"message\":\"Manual watering task deleted\"}");
}

// Device status and control handlers for Node-RED interface
void HunterWebServer::handleGetDeviceStatus() {
    if (!serverInstance) return;

    if (!scheduleManager) {
        String jsonError = "{\"status\":\"error\",\"message\":\"Schedule manager not available\"}";
        serverInstance->server.send(500, "application/json", jsonError);
        return;
    }

    String deviceStatus = scheduleManager->getDeviceStatusJSON();
    serverInstance->server.send(200, "application/json", deviceStatus);
    Serial.println("API: Device status requested");
}

void HunterWebServer::handleGetNextEvent() {
    if (!serverInstance) return;

    if (!scheduleManager) {
        String jsonError = "{\"status\":\"error\",\"message\":\"Schedule manager not available\"}";
        serverInstance->server.send(500, "application/json", jsonError);
        return;
    }

    String nextEvent = scheduleManager->getNextEventJSON();
    serverInstance->server.send(200, "application/json", nextEvent);
    Serial.println("API: Next event requested");
}

void HunterWebServer::handleDeviceCommand() {
    if (!serverInstance) return;

    if (!scheduleManager) {
        String jsonError = "{\"status\":\"error\",\"message\":\"Schedule manager not available\"}";
        serverInstance->server.send(500, "application/json", jsonError);
        return;
    }

    if (serverInstance->server.method() != HTTP_POST) {
        String jsonError = "{\"status\":\"error\",\"message\":\"POST method required\"}";
        serverInstance->server.send(405, "application/json", jsonError);
        return;
    }

    String command = serverInstance->server.arg("plain");
    if (command.length() == 0) {
        String jsonError = "{\"status\":\"error\",\"message\":\"Empty command body\"}";
        serverInstance->server.send(400, "application/json", jsonError);
        return;
    }

    bool success = scheduleManager->updateScheduleFromJSON(command);
    if (success) {
        String jsonResponse = "{\"status\":\"success\",\"message\":\"Command executed\"}";
        serverInstance->server.send(200, "application/json", jsonResponse);
        Serial.println("API: Device command executed");
    } else {
        String jsonError = "{\"status\":\"error\",\"message\":\"Command execution failed\"}";
        serverInstance->server.send(400, "application/json", jsonError);
        Serial.println("API: Device command failed");
    }
}

void HunterWebServer::handleFetchSchedules() {
    if (!serverInstance) return;

    // Add CORS headers
    serverInstance->server.sendHeader("Access-Control-Allow-Origin", "*");
    serverInstance->server.sendHeader("Access-Control-Allow-Methods", "POST, OPTIONS");
    serverInstance->server.sendHeader("Access-Control-Allow-Headers", "Content-Type");

    if (!httpClient) {
        String jsonError = "{\"status\":\"error\",\"message\":\"HTTP client not available\"}";
        serverInstance->server.send(500, "application/json", jsonError);
        return;
    }

    if (serverInstance->server.method() != HTTP_POST) {
        String jsonError = "{\"status\":\"error\",\"message\":\"POST method required\"}";
        serverInstance->server.send(405, "application/json", jsonError);
        return;
    }

    // Get optional days parameter (default 5)
    int days = 5;
    if (serverInstance->server.hasArg("days")) {
        days = serverInstance->server.arg("days").toInt();
        if (days < 1 || days > 5) {
            days = 5;
        }
    }

    Serial.println("API: Manual schedule fetch triggered (" + String(days) + " days)");

    // Trigger the fetch in the background
    bool success = httpClient->fetchSchedule(days);

    if (success) {
        String jsonResponse = "{\"status\":\"success\",\"message\":\"Schedules fetched successfully\",\"days\":" + String(days) + "}";
        serverInstance->server.send(200, "application/json", jsonResponse);
        Serial.println("API: Schedule fetch completed successfully");
    } else {
        String error = httpClient->getLastError();
        String jsonError = "{\"status\":\"error\",\"message\":\"Schedule fetch failed\",\"error\":\"" + error + "\"}";
        serverInstance->server.send(500, "application/json", jsonError);
        Serial.println("API: Schedule fetch failed - " + error);
    }
}

// MQTT configuration handlers
void HunterWebServer::handleGetMQTTConfig() {
    if (!serverInstance) return;

    if (!configManager) {
        String jsonError = "{\"status\":\"error\",\"message\":\"Config manager not available\"}";
        serverInstance->server.send(500, "application/json", jsonError);
        return;
    }

    JsonDocument doc;
    doc["mqtt_enabled"] = configManager->isMQTTEnabled();
    doc["mqtt_broker"] = configManager->getMQTTBroker();
    doc["mqtt_port"] = configManager->getMQTTPort();
    doc["mqtt_username"] = configManager->getMQTTUsername();
    doc["mqtt_topic_prefix"] = configManager->getMQTTTopicPrefix();
    doc["mqtt_retain"] = configManager->isMQTTRetainMessages();
    doc["mqtt_keep_alive"] = configManager->getMQTTKeepAlive();

    String jsonResponse;
    serializeJson(doc, jsonResponse);

    serverInstance->server.send(200, "application/json", jsonResponse);
    Serial.println("API: MQTT config requested");
}

void HunterWebServer::handleSetMQTTConfig() {
    if (!serverInstance) return;

    if (!configManager) {
        String jsonError = "{\"status\":\"error\",\"message\":\"Config manager not available\"}";
        serverInstance->server.send(500, "application/json", jsonError);
        return;
    }

    if (serverInstance->server.method() != HTTP_POST) {
        String jsonError = "{\"status\":\"error\",\"message\":\"POST method required\"}";
        serverInstance->server.send(405, "application/json", jsonError);
        return;
    }

    String body = serverInstance->server.arg("plain");
    if (body.length() == 0) {
        String jsonError = "{\"status\":\"error\",\"message\":\"Empty request body\"}";
        serverInstance->server.send(400, "application/json", jsonError);
        return;
    }

    JsonDocument doc;
    DeserializationError error = deserializeJson(doc, body);

    if (error) {
        String jsonError = "{\"status\":\"error\",\"message\":\"Invalid JSON\"}";
        serverInstance->server.send(400, "application/json", jsonError);
        return;
    }

    // Update MQTT configuration
    if (!doc["mqtt_enabled"].isNull()) {
        configManager->setMQTTEnabled(doc["mqtt_enabled"]);
    }
    if (!doc["mqtt_broker"].isNull()) {
        configManager->setMQTTBroker(doc["mqtt_broker"]);
    }
    if (!doc["mqtt_port"].isNull()) {
        configManager->setMQTTPort(doc["mqtt_port"]);
    }
    if (!doc["mqtt_username"].isNull()) {
        configManager->setMQTTUsername(doc["mqtt_username"]);
    }
    if (!doc["mqtt_password"].isNull()) {
        configManager->setMQTTPassword(doc["mqtt_password"]);
    }
    if (!doc["mqtt_topic_prefix"].isNull()) {
        configManager->setMQTTTopicPrefix(doc["mqtt_topic_prefix"]);
    }
    if (!doc["mqtt_retain"].isNull()) {
        configManager->setMQTTRetainMessages(doc["mqtt_retain"]);
    }
    if (!doc["mqtt_keep_alive"].isNull()) {
        configManager->setMQTTKeepAlive(doc["mqtt_keep_alive"]);
    }
    if (!doc["timezone"].isNull()) {
        float tz = doc["timezone"];
        int halfHours = (int)(tz * 2);
        configManager->setTimezoneOffset(halfHours);
    }

    String jsonResponse = "{\"status\":\"success\",\"message\":\"MQTT configuration updated\"}";
    serverInstance->server.send(200, "application/json", jsonResponse);
    Serial.println("API: MQTT configuration updated");
}

// Event logging handlers
void HunterWebServer::handleGetEvents() {
    if (!serverInstance || !eventLogger) {
        String response = "{\"error\":\"Event logger not initialized\"}";
        if (serverInstance) {
            serverInstance->server.send(500, "application/json", response);
        }
        return;
    }

    // Parse query parameters
    int limit = 100;
    time_t startDate = 0;
    time_t endDate = 0;

    if (serverInstance->server.hasArg("limit")) {
        limit = serverInstance->server.arg("limit").toInt();
        if (limit < 1) limit = 100;
        if (limit > 1000) limit = 1000;
    }

    if (serverInstance->server.hasArg("start_date")) {
        // Expected format: Unix timestamp
        startDate = serverInstance->server.arg("start_date").toInt();
    }

    if (serverInstance->server.hasArg("end_date")) {
        endDate = serverInstance->server.arg("end_date").toInt();
    }

    String jsonResponse = eventLogger->getEventsJson(limit, startDate, endDate);
    serverInstance->server.sendHeader("Access-Control-Allow-Origin", "*");
    serverInstance->server.send(200, "application/json", jsonResponse);
    Serial.println("API: Retrieved event logs (limit: " + String(limit) + ")");
}

void HunterWebServer::handleClearEvents() {
    if (!serverInstance || !eventLogger) {
        String response = "{\"error\":\"Event logger not initialized\"}";
        if (serverInstance) {
            serverInstance->server.send(500, "application/json", response);
        }
        return;
    }

    // Check if we should clear all or just old events
    bool clearAll = false;
    int daysToKeep = 365;

    if (serverInstance->server.hasArg("all")) {
        String allParam = serverInstance->server.arg("all");
        clearAll = (allParam == "true" || allParam == "1");
    }

    if (serverInstance->server.hasArg("days")) {
        daysToKeep = serverInstance->server.arg("days").toInt();
        if (daysToKeep < 1) daysToKeep = 365;
    }

    JsonDocument doc;

    if (clearAll) {
        bool success = eventLogger->clearAllEvents();
        doc["status"] = success ? "success" : "error";
        doc["message"] = success ? "All events cleared" : "Failed to clear events";
        doc["cleared"] = success ? "all" : 0;
    } else {
        int cleared = eventLogger->clearOldEvents(daysToKeep);
        doc["status"] = "success";
        doc["message"] = "Old events cleared";
        doc["cleared"] = cleared;
        doc["kept_days"] = daysToKeep;
    }

    String jsonResponse;
    serializeJson(doc, jsonResponse);
    serverInstance->server.sendHeader("Access-Control-Allow-Origin", "*");
    serverInstance->server.send(200, "application/json", jsonResponse);

    Serial.println("API: Cleared events (all=" + String(clearAll) + ", days=" + String(daysToKeep) + ")");
}

void HunterWebServer::handleGetEventStats() {
    if (!serverInstance || !eventLogger) {
        String response = "{\"error\":\"Event logger not initialized\"}";
        if (serverInstance) {
            serverInstance->server.send(500, "application/json", response);
        }
        return;
    }

    time_t startDate = 0;
    time_t endDate = 0;

    if (serverInstance->server.hasArg("start_date")) {
        startDate = serverInstance->server.arg("start_date").toInt();
    }

    if (serverInstance->server.hasArg("end_date")) {
        endDate = serverInstance->server.arg("end_date").toInt();
    }

    String jsonResponse = eventLogger->getStatistics(startDate, endDate);
    serverInstance->server.sendHeader("Access-Control-Allow-Origin", "*");
    serverInstance->server.send(200, "application/json", jsonResponse);
    Serial.println("API: Retrieved event statistics");
}
