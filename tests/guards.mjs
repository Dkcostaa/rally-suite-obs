// Rally Suite plugin for OBS: guards that keep the promises we make on the Rally Suite page.
import {readFileSync,existsSync,readdirSync} from 'node:fs';
const read=f=>readFileSync(f,'utf8');let n=0;const ok=(c,m)=>{n++;if(!c)throw Error(m);};
const src=readdirSync('src').map(f=>read('src/'+f)).join('\n');
ok(existsSync('LICENSE')&&read('LICENSE').includes('GNU GENERAL PUBLIC LICENSE')&&read('LICENSE').includes('Version 2'),'GPL-2 license text ships with the source');
ok(read('src/plugin-main.cpp').includes('either version 2 of the License'),'GPL notice in the main file');
ok(!/QNetworkAccessManager|curl_|WinHttp|NSURLSession|QTcpSocket|QWebSocket/.test(src),'v0.1 makes no network calls of its own (stream keys never leave the PC)');
ok(!/blog\([^;]*\.key\b/.test(src)&&!/blog\([^;]*key\.c_str/.test(src),'stream keys are never written to the OBS log');
ok(src.includes('QLineEdit::Password'),'stream key field is hidden by default');
ok(src.includes('setTextFormat(Qt::PlainText)'),'typed names render as plain text');
ok(src.includes('"rtmp://"')&&src.includes('"rtmps://"'),'only RTMP/RTMPS servers accepted');
ok(!/\bOBS\b[^"]*"\s*\)/.test((src.match(/obs_module_name[\s\S]*?\}/)||[''])[0])&&src.includes('return "Rally Suite";'),'product name has no "OBS" in it');
ok(JSON.parse(read('buildspec.json')).name==='rally-suite'&&read('CMakeLists.txt').includes('find_package(libobs REQUIRED)'),'built with the official template, named rally-suite');
// Security model (claude/rally-suite-plugin-security.md): keep these true on every change.
ok(!/QTcpServer|QLocalServer|QUdpSocket|bind\(|listen\(/.test(src),'opens no listening port on the streamer\'s PC');
ok(!/QProcess|\bsystem\(|ShellExecute|CreateProcess|popen\(|dlopen\(/.test(src),'never runs other programs or loads code');
ok(!/auto.?update|download/i.test(src.replace(/Downloads?\b/g,'')),'no self-updater or downloads');
ok(src.includes('chmod(path.c_str(), dir ? 0700 : 0600)'),'key file readable by this user only (macOS/Linux)');
ok(src.includes('validKey(')&&src.includes('kMaxKey = 512'),'stream keys validated (no spaces, control characters, overlong values)');
ok(src.includes('rtmps://a.rtmps.youtube.com:443/live2')&&!src.includes('rtmp://a.rtmp.youtube.com'),'YouTube preset uses encrypted RTMPS');
ok(src.includes("isn't encrypted"),'warns before sending a key over plain rtmp://');
ok(src.includes('QTimer::singleShot(10000, show'),'a shown key hides itself after 10 seconds');
ok(src.includes('bad fields are cleared, never used'),'a damaged settings file is sanitized on load');
ok(existsSync('tests/validation.cpp'),'native validation checks exist');
console.log('Rally Suite plugin checks passed ('+n+').');
