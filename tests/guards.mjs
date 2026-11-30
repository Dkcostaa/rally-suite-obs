// Rally Suite plugin for OBS: guards that keep the promises we make on the Rally Suite page.
import {readFileSync,existsSync,readdirSync} from 'node:fs';
const read=f=>readFileSync(f,'utf8');let n=0;const ok=(c,m)=>{n++;if(!c)throw Error(m);};
const src=readdirSync('src').map(f=>read('src/'+f)).join('\n');
ok(existsSync('LICENSE')&&read('LICENSE').includes('GNU GENERAL PUBLIC LICENSE')&&read('LICENSE').includes('Version 2'),'GPL-2 license text ships with the source');
ok(read('src/plugin-main.cpp').includes('either version 2 of the License'),'GPL notice in the main file');
// Network: the ONLY allowed call is the once-a-day update check, in update-check.cpp, to one fixed GitHub URL.
const files=readdirSync('src').filter(f=>!f.startsWith('update-check')).map(f=>read('src/'+f)).join('\n'),upd=read('src/update-check.cpp');
ok(!/QNetwork|curl_|WinHttp|NSURLSession|QTcpSocket|QWebSocket|QSslSocket/.test(files),'no network code outside the update check (stream keys never leave the PC)');
ok((upd.match(/https:\/\/[^"]+/g)||[]).sort().join(' ')==='https://api.github.com/repos/Dkcostaa/rally-suite-obs/releases/latest https://github.com/Dkcostaa/rally-suite-obs/releases/latest','update check talks only to this repo\'s official release page');
ok(!/ignoreSslErrors|setPeerVerifyMode|VerifyNone/.test(upd),'update check never weakens TLS certificate checks');
ok(upd.includes('ManualRedirectPolicy')&&upd.includes('kMaxBytes')&&upd.includes('setTransferTimeout'),'update check: no redirects, size cap, timeout');
ok(!/html_url|browser_download_url|assets|tarball|zipball|\bpost\(|\bput\(/.test(upd),'update check never follows links or downloads files from the response, and only reads');
ok(!/obs_|getenv|QSysInfo|hostName|machine/.test(upd.replace('#include','')),'update check sends nothing about the streamer or their PC');
ok(read('src/rally-dock.cpp').includes('UpdateCheck::releasesPage()')&&!/openUrl\([^)]*version/.test(read('src/rally-dock.cpp')),'"Get it" opens the fixed official page only');
ok(read('src/multistream.cpp').includes('"check_updates", true'),'update check can be turned off and is remembered');
ok(!/blog\([^;]*\.key\b/.test(src)&&!/blog\([^;]*key\.c_str/.test(src),'stream keys are never written to the OBS log');
ok(src.includes('QLineEdit::Password'),'stream key field is hidden by default');
ok(src.includes('setTextFormat(Qt::PlainText)'),'typed names render as plain text');
ok(src.includes('"rtmp://"')&&src.includes('"rtmps://"'),'only RTMP/RTMPS servers accepted');
ok(!/\bOBS\b[^"]*"\s*\)/.test((src.match(/obs_module_name[\s\S]*?\}/)||[''])[0])&&src.includes('return "Rally Suite";'),'product name has no "OBS" in it');
ok(JSON.parse(read('buildspec.json')).name==='rally-suite'&&read('CMakeLists.txt').includes('find_package(libobs REQUIRED)'),'built with the official template, named rally-suite');
// Security model (claude/rally-suite-plugin-security.md): keep these true on every change.
ok(!/QTcpServer|QLocalServer|QUdpSocket|bind\(|listen\(/.test(src),'opens no listening port on the streamer\'s PC');
ok(!/QProcess|\bsystem\(|ShellExecute|CreateProcess|popen\(|dlopen\(/.test(src),'never runs other programs or loads code');
ok(!/auto.?update|QFile\b.*write|QProcess|download\(/i.test(src.replace(/Downloads?\b/g,'')),'no self-updater: the plugin never downloads or installs anything');
ok(src.includes('chmod(path.c_str(), dir ? 0700 : 0600)'),'key file readable by this user only (macOS/Linux)');
ok(src.includes('validKey(')&&src.includes('kMaxKey = 512'),'stream keys validated (no spaces, control characters, overlong values)');
ok(src.includes('rtmps://a.rtmps.youtube.com:443/live2')&&!src.includes('rtmp://a.rtmp.youtube.com'),'YouTube preset uses encrypted RTMPS');
ok(src.includes("isn't encrypted"),'warns before sending a key over plain rtmp://');
ok(src.includes('QTimer::singleShot(10000, show'),'a shown key hides itself after 10 seconds');
ok(src.includes('bad fields are cleared, never used'),'a damaged settings file is sanitized on load');
ok(existsSync('tests/validation.cpp'),'native validation checks exist');
console.log('Rally Suite plugin checks passed ('+n+').');
