#pragma once
// Вбудований веб-інтерфейс. Без зовнішніх шрифтів і бібліотек: має працювати в режимі
// точки доступу, коли інтернету немає.
#include "config.h"
// Версія в адресі стилів: браузер кешує app.css надовго і бере новий лише після оновлення прошивки.
#define CSS_LINK "<link rel=\"stylesheet\" href=\"/app.css?v=" FW_VERSION "-" __TIME__ "\">"
// Мова сторінок: /lang.js задає window.LANG (налаштування плати), /i18n.js - словник, T() і i18nDom().
// Тексти в коді сторінок - українською; англійською їх замінює i18nDom() (статичні) і T() (у скриптах).
#define I18N_LINK "<script src=\"/lang.js\"></script><script src=\"/i18n.js?v=" FW_VERSION "-" __TIME__ "\"></script>"
// Масштаб сторінки (на кожному пристрої свій, зберігається в браузері). Виконується до першого
// малювання, щоб сторінка не «стрибала». Тут же панель «− Екран +» (zoomBar) - однакова для всіх сторінок.
// За замовчуванням - «Вмістити в екран», база - Full HD:
//  - Статус і Статистика: масштаб такий, щоб уся сторінка вмістилась у вікно без прокрутки (80-200 %).
//    Висоту вмісту (у px розмітки, без масштабу) сторінка повідомляє після першої відповіді плати
//    (fitReady) і далі при кожній зміні. Остання висота запам'ятовується окремо для кожної сторінки й
//    вигляду («Поруч» / «Окремо»), тож після оновлення сторінки нічого не стрибає.
//    Зменшення - одразу (щоб не з'явилась прокрутка), збільшення - через 1,5 с (щоб не «дихало»).
//  - Налаштування: 100 %, на екранах ширших за 1920 px - пропорційно ширині.
//  - вікно вужче за 1100 px (телефон, планшет, вузьке вікно): 100 %, звичайна перебудова розмітки.
// Розмітка реагує на ширину з урахуванням масштабу (@container замість @media). Масштаб ніколи не
// робить розмітку вужчою за 1100 px у режимі «вмістити» і вужчою за 300 px у ручному режимі.
#define ZOOM_JS "<script>" \
  "(function(){var d=document.documentElement,S=[.8,.9,1,1.1,1.25,1.5,1.75,2],P=location.pathname," \
  "st=/^\\/stats/.test(P),fp=st||P==='/'||P==='/index.html',H=0,tm=0,fon=0;" \
  "function ls(k,v){try{if(v===undefined)return localStorage.getItem(k);if(v===null)localStorage.removeItem(k);else localStorage.setItem(k,v)}catch(e){return null}}" \
  "function get(){return +ls('zoom')||0}" \
  "function hk(){return 'zfit_'+(st?'s_':'')+(ls('view')||'side')}" \
  "function r2(x){return Math.floor(x*100)/100}" \
  "function fit(){var w=innerWidth;if(w<1100)return 1;var fb=Math.min(2,Math.max(1,w/1920));" \
  "if(!fp||!H)return fb;return Math.max(.8,Math.min(2,w/1100,(innerHeight-4)/H))}" \
  "function apply(){var v=get(),a=r2(fit()),m=Math.max(1,r2(innerWidth/300)),f=Math.min(v||a,m);" \
  "d.style.zoom=f===1?'':f;window.ZOOM={auto:!v,v:v,f:f,a:a,max:m,steps:S}}" \
  "function ev(n){dispatchEvent(new Event(n))}" \
  "if(fp)H=+ls(hk())||0;apply();addEventListener('resize',apply);" \
  "window.setZoom=function(v){ls('zoom',v?String(v):null);apply();ev('resize');ev('zoomchange')};" \
  "window.zoomFit=function(h){if(!fp||!h||innerWidth/window.ZOOM.f<1100)return;H=h;ls(hk(),String(h));if(get())return;" \
  "var cur=window.ZOOM.f,nf=Math.min(r2(fit()),window.ZOOM.max);clearTimeout(tm);" \
  "if(nf<cur-.001){apply();ev('zoomchange')}else if(nf>cur+.02)tm=setTimeout(function(){apply();ev('zoomchange')},1500)};" \
  "window.fitReady=function(){if(fon||!fp)return;fon=1;var f=function(){window.zoomFit(document.body.offsetHeight)};f();" \
  "if(window.ResizeObserver)new ResizeObserver(f).observe(document.body)};" \
  "window.zoomBar=function(){var g=function(i){return document.getElementById(i)},zm=g('zm'),zv=g('zv'),zp=g('zp');if(!zv)return;" \
  "var box=zv.parentNode,hc=box.parentNode,alt=document.querySelector('main .tools'),nav=document.querySelector('nav.tabs');" \
  "var place=function(){if(!alt||!nav)return;var t=getComputedStyle(nav).position==='fixed'?alt:hc;if(box.parentNode!==t)t.insertBefore(box,t===hc?null:t.firstChild)};" \
  "var t=window.T||function(s,a){return s.replace('{0}',a)};" \
  "var upd=function(){place();var z=window.ZOOM,p=Math.round(z.f*100)+'%';zv.textContent=z.auto?t('Екран'):p;" \
  "zv.title=z.auto?t('Вмістити в екран (зараз {0}). Кнопки − / + задають масштаб вручну',p):t('Натисніть, щоб повернути «Вмістити в екран»');" \
  "zm.disabled=z.f<=S[0]+1e-6;zp.disabled=!S.some(function(x){return x>z.f+1e-6&&x<=z.max+1e-6})};" \
  "zm.onclick=function(){var f=window.ZOOM.f,n=S.filter(function(x){return x<f-1e-6}).pop();if(n)window.setZoom(n)};" \
  "zp.onclick=function(){var f=window.ZOOM.f,n=S.filter(function(x){return x>f+1e-6})[0];if(n)window.setZoom(n)};" \
  "zv.onclick=function(){window.setZoom(0)};addEventListener('zoomchange',upd);addEventListener('resize',upd);upd()};" \
  "})();" \
  "</script>"

static const char APP_CSS[] = R"CSS(
:root{--bg:#0d1524;--panel:#15203a;--panel2:#1b2846;--line:#263556;--text:#e8eef9;--muted:#8796b3;
--accent:#27c4e6;--ok:#33d17a;--warn:#f4b740;--bad:#ff5b61;--cold:#4d8dff;--r:14px}
*{box-sizing:border-box}
/* атрибут hidden має ховати елемент завжди, навіть якщо клас задає display:flex/grid */
[hidden]{display:none!important}
/* ширина для @container - з урахуванням масштабу сторінки (zoom на html) */
html{container-type:inline-size}
html,body{margin:0;background:var(--bg);color:var(--text);
font:15px/1.45 system-ui,-apple-system,"Segoe UI",Roboto,"Noto Sans",Ubuntu,sans-serif;-webkit-text-size-adjust:100%}
body{padding-bottom:calc(60px + env(safe-area-inset-bottom))}
a{color:var(--accent)}
.num{font-variant-numeric:tabular-nums}
header.top{position:sticky;top:0;z-index:5;display:flex;justify-content:space-between;align-items:center;gap:12px;
padding:calc(10px + env(safe-area-inset-top)) 16px 10px;background:rgba(13,21,36,.94);border-bottom:1px solid var(--line)}
.dev{font-weight:650;font-size:17px}
.sub{color:var(--muted);font-size:12px}
.link{display:flex;gap:7px;align-items:center;font-size:13px;color:var(--muted);text-align:right}
.link i{flex:none;width:9px;height:9px;border-radius:50%;background:var(--muted)}
.link.on i{background:var(--ok);box-shadow:0 0 0 3px rgba(51,209,122,.18)}
.link.off i{background:var(--bad)}
main{max-width:1040px;margin:0 auto;padding:14px;display:grid;grid-template-columns:minmax(0,1fr);gap:14px}
main.narrow{max-width:640px}
.col{display:grid;gap:14px;align-content:start;min-width:0}
/* «Окремо» на ПК: одна колонка 1040 px. Кнопки Заряд/Розряд/Баланс шириною рівно в один стовпець
   параметрів, параметри у 4 стовпці, комірки по 8 (дві на стовпець) - усі краї на одних лініях */
@container (min-width:900px){main.dash{max-width:1040px}
 main.dash .c1{grid-template-columns:minmax(0,1fr) calc((100% - 5px)/4);align-items:stretch}
 main.dash .pack{grid-column:1;grid-row:1}
 main.dash .sw{grid-column:2;grid-row:1;grid-template-columns:1fr;grid-auto-rows:1fr}
 main.dash .kv{grid-column:1/-1;grid-template-columns:repeat(4,minmax(0,1fr))}}
.card{background:var(--panel);border:1px solid var(--line);border-radius:var(--r);padding:14px}
h2{margin:0 0 10px;font-size:14px;font-weight:600;color:var(--muted);display:flex;justify-content:space-between;gap:8px}
.card>h2{color:var(--text);font-size:16px}
body.stale .live{opacity:.5;transition:opacity .4s}

/* Вкладки батарей */
.bats{grid-column:1/-1;display:flex;gap:8px;overflow-x:auto}
.bat{flex:1 1 0;min-width:140px;display:flex;align-items:center;gap:10px;padding:10px 14px;border-radius:12px;
background:var(--panel);border:1px solid var(--line);color:var(--muted);text-align:left}
.bat i{flex:none;width:9px;height:9px;border-radius:50%;background:var(--bad)}
.bat.online i{background:var(--ok)}
.bat span{flex:1;min-width:0;white-space:nowrap;overflow:hidden;text-overflow:ellipsis}
.bat b{font-size:17px;font-weight:650;color:var(--text)}
@container (max-width:420px){.bat{min-width:0;gap:6px;padding:9px 10px}.bat span{font-size:14px}.bat b{font-size:15px}}
@container (max-width:340px){.bat{gap:5px;padding:8px 7px}.bat span{font-size:13px}.bat b{font-size:14px}}
.bat.on{border-color:var(--accent);color:var(--text);box-shadow:inset 0 -2px 0 var(--accent)}

/* Панель над батареями: перемикач «Поруч / Окремо» (масштаб - у шапці) */
.tools{grid-column:1/-1;display:flex;justify-content:flex-end;flex-wrap:wrap;gap:8px}
.tools:not(:has(>:not([hidden]))){display:none}  /* порожній рядок (одна батарея, масштаб у шапці) не займає місця */
.viewsw,.zoom{display:flex;align-items:center;gap:2px;padding:3px;border-radius:10px;background:var(--panel);
border:1px solid var(--line)}
.viewsw button,.zoom button{padding:6px 12px;border:0;border-radius:7px;background:transparent;color:var(--muted);font-size:13px}
.viewsw button.on{background:var(--panel2);color:var(--text)}
.zoom button{min-width:34px;padding:6px 8px;font-size:15px}
.zoom button.zv{min-width:58px;font-size:13px;font-variant-numeric:tabular-nums}
.zoom button:hover:not(:disabled),.viewsw button:hover{color:var(--text)}
/* шапка: вкладки і масштаб поруч, по центру. У телефонній розмітці (вкладки внизу екрана) zoomBar() переносить
   кнопки масштабу в рядок над батареями - зокрема коли сторінку збільшили настільки, що вона стала «телефонною» */
.hc{display:flex;align-items:center;gap:12px;min-width:0}
header.top .zoom{padding:2px}
header.top .zoom button{padding:6px 8px}
@container (max-width:380px){.zoom button{min-width:28px;padding:6px 7px}.zoom button.zv{min-width:44px;font-size:12px}
 .viewsw button{padding:6px 9px}}
body.sidemode .col,body.sidemode .bats{display:none}

/* Батареї поруч */
.side{grid-column:1/-1;display:grid;grid-template-columns:repeat(var(--n,2),minmax(0,1fr));gap:10px;align-items:start}
.mgrid{display:grid;grid-template-columns:minmax(0,1fr);gap:0 18px;align-items:start}
/* ПК: кожна батарея в одну колонку, показники у 2 стовпці - обидві вміщаються на один екран */
@container (min-width:1100px){.side{gap:14px}.side .card{padding:14px 16px}
 .side.n1 .mkv,.side.n2 .mkv{display:grid;grid-template-columns:minmax(0,1fr) minmax(0,1fr);column-gap:22px}
 .side.n1 .mkv h3,.side.n2 .mkv h3{grid-column:1/-1}
 .side.n1 .mbatt,.side.n2 .mbatt{height:64px}.side.n1 .mbatt .soc,.side.n2 .mbatt .soc{font-size:30px}}
/* телефон і три батареї: колонки гортаються пальцем */
@container (max-width:700px){.side.n3{grid-template-columns:none;grid-auto-flow:column;grid-auto-columns:78%;overflow-x:auto;
 scroll-snap-type:x mandatory;padding-bottom:4px}.side.n3 .card{scroll-snap-align:start}}
.side .card{padding:12px;min-width:0}
.side .card.stale>*:not(.bh){opacity:.5}
.bh{display:flex;align-items:center;gap:8px;margin:0 0 10px;padding:0;border:0;background:none;color:var(--text);
width:100%;text-align:left;font:inherit}
.bh i{flex:none;width:9px;height:9px;border-radius:50%;background:var(--bad)}
.bh.on i{background:var(--ok)}
.bh b{font-size:15px;font-weight:650;line-height:1.25;overflow:hidden;overflow-wrap:anywhere;
display:-webkit-box;-webkit-box-orient:vertical;-webkit-line-clamp:2}  /* довга назва - до двох рядків */
.mbatt{position:relative;height:54px;border:2px solid #3a4c74;border-radius:11px;padding:4px;margin-right:8px}
.mbatt:after{content:"";position:absolute;right:-8px;top:50%;transform:translateY(-50%);width:5px;height:18px;
border-radius:0 4px 4px 0;background:#3a4c74}
.mbatt .fill{border-radius:7px}
.mbatt .soc{font-size:26px;padding-top:6px}
.mbatt .soc span{font-size:14px}
.mflow{display:flex;justify-content:space-between;gap:6px;margin:8px 0;font-size:13px;color:var(--muted)}
.mflow b{color:var(--text);font-weight:600;white-space:nowrap}
.mchips{display:flex;flex-wrap:wrap;gap:4px;margin:0 0 6px}
.mchip{font-size:11px;font-weight:600;padding:3px 7px;border-radius:6px;border:1px solid var(--line);color:var(--muted)}
.mchip.on{color:var(--ok);border-color:rgba(51,209,122,.5)}
.mchip.bal.on{color:var(--warn);border-color:rgba(244,183,64,.5)}
/* вузька колонка: значення, що не вміщається поруч з назвою, переходить на наступний рядок, а не обрізає назву */
.mkv div{display:flex;flex-wrap:wrap;justify-content:space-between;align-items:baseline;gap:0 6px;padding:6px 0;border-top:1px solid var(--line);font-size:13px}
.mkv span{color:var(--muted);min-width:0}
.mkv b{font-weight:600;white-space:nowrap;margin-left:auto}
.mkv h3{margin:10px 0 2px;font-size:12px;font-weight:600;color:var(--muted)}
.mcells{display:grid;grid-template-columns:repeat(auto-fill,minmax(64px,1fr));gap:4px;margin-top:10px}
.cm{display:flex;justify-content:space-between;gap:3px;padding:4px 5px;border-radius:6px;background:var(--panel2);font-size:12px}
.cm span{color:var(--muted)}
.cm.max{box-shadow:inset 0 0 0 1px var(--bad)}.cm.max span{color:var(--bad)}
.cm.min{box-shadow:inset 0 0 0 1px var(--cold)}.cm.min span{color:var(--cold)}
.malarm{margin:8px 0 0;padding:6px 8px;border-radius:7px;font-size:12px;background:rgba(255,91,97,.12);border:1px solid rgba(255,91,97,.35)}
.mwait{font-size:13px;color:var(--muted);margin:6px 0 0}

/* Батарея */
.pack{display:grid;gap:10px}
.batt{position:relative;height:88px;border:3px solid #3a4c74;border-radius:16px;padding:5px;margin-right:12px}
.batt:after{content:"";position:absolute;right:-13px;top:50%;transform:translateY(-50%);width:8px;height:28px;
border-radius:0 6px 6px 0;background:#3a4c74}
.fill{height:100%;width:0;border-radius:9px;background-color:var(--ok);transition:width .8s ease,background-color .8s}
.fill.mid{background-color:var(--warn)}
.fill.low{background-color:var(--bad)}
.fill.chg{background-image:repeating-linear-gradient(90deg,rgba(255,255,255,.18) 0 10px,transparent 10px 22px);
animation:flow 1s linear infinite}
@keyframes flow{from{background-position:0 0}to{background-position:22px 0}}
@media(prefers-reduced-motion:reduce){.fill.chg{animation:none}.fill{transition:none}}
.soc{position:absolute;inset:0;display:flex;align-items:baseline;justify-content:center;padding-top:14px;gap:2px;
font-size:44px;font-weight:700;letter-spacing:-.5px;text-shadow:0 1px 8px rgba(0,0,0,.5)}
.soc span{font-size:20px;opacity:.8}
.flow{display:flex;justify-content:space-between;font-size:14px;color:var(--muted)}
.flow b{color:var(--text);font-weight:600}

/* Перемикачі */
.sw{display:grid;grid-template-columns:repeat(3,1fr);gap:8px}
.pill{display:flex;align-items:center;justify-content:center;gap:8px;padding:10px 6px;border-radius:10px;
background:var(--panel);border:1px solid var(--line);color:var(--muted);font-weight:600;font-size:14px}
.pill i{width:10px;height:10px;border-radius:50%;background:#43506b}
.pill.on{color:var(--text)}
.pill.on i{background:var(--ok)}
#swBal.on i{background:var(--warn)}

/* Параметри */
.kv{display:grid;grid-template-columns:1fr 1fr;gap:1px;background:var(--line);border:1px solid var(--line);
border-radius:var(--r);overflow:hidden}
.kv div{background:var(--panel);padding:9px 12px;min-width:0}
.kv span{display:block;color:var(--muted);font-size:12px;white-space:nowrap;overflow:hidden;text-overflow:ellipsis}
@container (max-width:420px){.kv span{white-space:normal}}  /* вузький телефон: довга назва в два рядки замість «…» */
.kv b{font-size:18px;font-weight:600}
.kv em{font-style:normal}
.kv small{font-size:12px;color:var(--muted);font-weight:500;margin-left:3px}
.c-v{color:#7fe3f7}.c-i{color:#9fe8b8}.c-p{color:#ffd27a}.c-t{color:#ffb38a}.c-d{color:#c3b5ff}

/* Комірки */
.cells{display:grid;grid-template-columns:repeat(2,1fr);gap:8px}
@container (min-width:560px){.cells{grid-template-columns:repeat(4,1fr)}}
@container (min-width:900px){.cells{grid-template-columns:repeat(6,minmax(0,1fr))}}
.cell{display:grid;grid-template-columns:auto 1fr;align-items:center;gap:0 10px;background:var(--panel2);
border:1px solid var(--line);border-radius:10px;padding:8px 10px}
.cell .n{grid-row:span 2;width:30px;height:30px;border-radius:8px;display:grid;place-items:center;background:#24345a;
color:var(--muted);font-size:12px;font-weight:700}
.cell .v{font-size:17px;font-weight:650;white-space:nowrap}
.cell .r{font-size:11px;color:var(--muted)}
.cell.max{border-color:var(--bad)}.cell.max .n{background:var(--bad);color:#fff}
.cell.min{border-color:var(--cold)}.cell.min .n{background:var(--cold);color:#fff}
/* ПК «Окремо»: по 8 комірок у ряд (дві на стовпець параметрів), плитки трохи компактніші */
@container (min-width:1100px){.cells{grid-template-columns:repeat(8,minmax(0,1fr))}
 .cell{padding:7px 8px;gap:0 8px}.cell .n{width:26px;height:26px}.cell .v{font-size:16px}}
/* дуже вузько (телефон 320 px або збільшений масштаб): компактні плитки, щоб дві вміщались у ряд */
@container (max-width:340px){.cells{grid-template-columns:repeat(2,minmax(0,1fr));gap:6px}
 .cell{padding:7px;gap:0 7px}.cell .n{width:24px;height:24px;font-size:11px}.cell .v{font-size:15px}}
.legend{display:flex;flex-wrap:wrap;gap:6px 14px;font-size:12px;color:var(--muted);margin-top:10px}
.legend span{white-space:nowrap}
.legend i{display:inline-block;width:9px;height:9px;border-radius:3px;margin-right:5px}
.empty{color:var(--muted);font-size:14px;margin:4px 0}
ul.alarms{margin:0;padding:0;list-style:none;display:grid;gap:6px}
ul.alarms li{padding:8px 10px;border-radius:9px;background:rgba(255,91,97,.12);border:1px solid rgba(255,91,97,.35)}
ul.alarms li.info{background:rgba(51,209,122,.1);border-color:rgba(51,209,122,.35)}

/* Статистика */
.today{display:grid;grid-template-columns:1fr 1fr;gap:12px 16px}
@container (min-width:560px){.today{grid-template-columns:repeat(4,1fr)}}
.today div span{display:block;color:var(--muted);font-size:12px}
.today div b{font-size:22px;font-weight:650}
.today div b small{font-size:13px;color:var(--muted);font-weight:500;margin-left:3px}
.now{display:flex;align-items:flex-start;gap:8px;margin:0 0 12px;font-size:14px;color:var(--muted)}
.now i{flex:none;width:10px;height:10px;margin-top:5px;border-radius:50%;background:#43506b}
.now.dis i{background:var(--warn)}.now.chg i{background:var(--ok)}.now.idle i{background:var(--cold)}
.now b{color:var(--text)}
.tblw{overflow-x:auto;margin:0 -14px;padding:0 14px}
/* Статистика «Окремо». Телефон: Сьогодні -> По днях -> Переходи (натиснули на день - переходи одразу
   під таблицею); ПК: зліва Сьогодні і Переходи, справа По днях. Ширина як на сторінці Статус. */
main.stats>.col{display:contents}
body:not(.sidemode) main.stats{max-width:640px}
main.stats .sec-today{order:1}main.stats .sec-days{order:2}main.stats .sec-ev{order:3}
@container (min-width:960px){body:not(.sidemode) main.stats{max-width:1040px}
 main.stats{grid-template-columns:minmax(0,5fr) minmax(0,6fr);align-items:start}
 main.stats>.bats,main.stats>.banner{grid-column:1/-1}
 main.stats>.col{display:grid;order:1}main.stats .sec-days{order:2}
 main.stats .today{grid-template-columns:repeat(3,minmax(0,1fr))}main.stats .today div b{font-size:20px;white-space:nowrap}}
body.sidemode main.stats>.sec-days,body.sidemode main.stats>.col{display:none}
/* Статистика «Поруч»: картка на батарею - сьогодні, переходи, останні дні */
.bh .bsoc{margin-left:auto;flex:none;font-size:15px;font-weight:650}
.scard .now{margin:0 0 8px;font-size:13px}.scard .now i{margin-top:4px}
h3.sh{display:flex;justify-content:space-between;align-items:baseline;gap:6px;margin:14px 0 4px;font-size:13px;font-weight:600}
h3.sh small{font-size:11px;font-weight:500;color:var(--muted);text-align:right}
.scard .empty{font-size:13px}
ul.ev.cmp li{grid-template-columns:3.1em 4.9em minmax(0,1fr);gap:6px;padding:6px 0;font-size:13px}
ul.ev.cmp li small{font-size:12px}
ul.ev.cmp .tag{margin:0 4px 0 0}
table.t.cmp{font-size:13px}
table.t.cmp th,table.t.cmp td{padding:6px 4px}
table.t.cmp th:first-child,table.t.cmp td:first-child{padding-left:0}
table.t.cmp tbody tr.sel td:first-child{padding-left:6px}
table.t.cmp .ln{display:none}
/* ПК: у картці під показниками дві колонки - переходи і останні дні (картка вдвічі нижча) */
@container (min-width:1100px){.side.n1 .sgrid,.side.n2 .sgrid{display:grid;grid-template-columns:minmax(0,1fr) minmax(0,1fr);gap:0 20px}
 .side.n2 .sgrid ul.ev.cmp li{grid-template-columns:3em minmax(0,1fr)}.side.n2 .sgrid ul.ev.cmp li small{grid-column:1/-1}}
/* вузька колонка (телефон, дві батареї): переходи у два рядки, коротші дати */
@container (max-width:700px){ul.ev.cmp li{grid-template-columns:3em minmax(0,1fr)}ul.ev.cmp li small{grid-column:1/-1}
 table.t.cmp{font-size:12px}table.t.cmp th,table.t.cmp td{padding:5px 2px}table.t.cmp .wd,table.t.cmp .lw{display:none}
 table.t.cmp .ln{display:inline}table.t.cmp th{white-space:normal;vertical-align:bottom}}
/* телефон 320-360 px з двома батареями: без колонки «Заряд» (вона є в «Окремо») */
@container (max-width:360px){table.t.cmp th:nth-child(4),table.t.cmp td:nth-child(4){display:none}
 ul.ev.cmp li{font-size:12px;gap:4px}}
table.t{width:100%;border-collapse:collapse;font-size:14px;font-variant-numeric:tabular-nums}
table.t th{font-size:12px;font-weight:500;color:var(--muted);text-align:right;padding:6px 8px;white-space:nowrap}
table.t td{text-align:right;padding:9px 8px;border-top:1px solid var(--line);white-space:nowrap}
table.t th:first-child,table.t td:first-child{text-align:left;padding-left:0}
table.t tbody tr{cursor:pointer}
@container (max-width:440px){table.t{font-size:13px}table.t th,table.t td{padding-left:3px;padding-right:3px}table.t .wd{display:none}table.t th{white-space:normal;vertical-align:bottom}}
table.t tbody tr.sel td{background:var(--panel2)}
table.t tbody tr.sel td:first-child{box-shadow:inset 3px 0 0 var(--accent);padding-left:8px}
ul.ev{list-style:none;margin:0;padding:0;display:grid;gap:0}
ul.ev li{display:grid;grid-template-columns:4.2em 6.5em 1fr;gap:8px;padding:9px 0;border-top:1px solid var(--line);font-size:14px;align-items:baseline}
ul.ev li:first-child{border-top:0}
ul.ev li .st{font-weight:650}
ul.ev li.dis .st{color:var(--warn)}ul.ev li.chg .st{color:var(--ok)}ul.ev li.idle .st{color:var(--cold)}
ul.ev li small{color:var(--muted);font-size:13px}
a.btn{display:inline-block;padding:10px 14px;border-radius:9px;border:1px solid var(--line);background:var(--panel2);
color:var(--text);font-weight:600;text-decoration:none}

/* Вкладки */
nav.tabs{position:fixed;left:0;right:0;bottom:0;display:flex;background:var(--panel);border-top:1px solid var(--line);
padding-bottom:env(safe-area-inset-bottom);z-index:5}
nav.tabs a{flex:1;text-align:center;padding:13px 0;color:var(--muted);text-decoration:none;font-weight:600}
nav.tabs a.on{color:var(--accent);box-shadow:inset 0 2px 0 var(--accent)}
/* ПК: вкладки в шапці, нижньої панелі немає */
@container (min-width:900px){body{padding-bottom:0}
 header.top{display:grid;grid-template-columns:1fr auto 1fr}
 header.top>.link{justify-self:end}
 nav.tabs{position:static;border:0;background:none;padding:0;gap:4px}
 nav.tabs a{flex:none;padding:8px 16px;border-radius:9px}
 nav.tabs a:hover{color:var(--text);background:var(--panel)}
 nav.tabs a.on{box-shadow:none;background:var(--panel2);color:var(--text)}}

/* Форми */
label.f{display:block;margin:12px 0}
label.f span{display:block;font-size:12px;color:var(--muted);margin-bottom:4px}
input,select{width:100%;padding:10px 12px;border-radius:9px;border:1px solid var(--line);background:#0f1930;
color:var(--text);font:inherit;font-size:16px}  /* 16px: iOS не збільшує сторінку при фокусі */
input[type=checkbox]{width:18px;height:18px;accent-color:var(--accent)}
input:focus-visible,select:focus-visible,button:focus-visible,a:focus-visible{outline:2px solid var(--accent);outline-offset:2px}
fieldset{border:0;padding:0;margin:0;min-width:0}
fieldset:disabled{opacity:.45}
.row{display:flex;gap:10px;flex-wrap:wrap}
.row>*{flex:1 1 140px}
button{padding:10px 14px;border-radius:9px;border:1px solid var(--line);background:var(--panel2);color:var(--text);
font:inherit;font-weight:600;cursor:pointer}
button:disabled{opacity:.5;cursor:default}
button.pri{background:var(--accent);border-color:var(--accent);color:#04202a}
button.danger{color:var(--bad)}
.btns{display:flex;gap:8px;flex-wrap:wrap;margin-top:12px}
.list{display:grid;gap:6px;margin:10px 0;max-height:280px;overflow:auto}
.item{display:flex;justify-content:space-between;align-items:center;gap:10px;padding:9px 11px;border-radius:9px;
background:var(--panel2);border:1px solid var(--line);text-align:left;width:100%;font-weight:500}
.item.sel{border-color:var(--accent)}
.item small{color:var(--muted);white-space:nowrap}
.tag{font-size:11px;padding:1px 6px;border-radius:5px;background:var(--accent);color:#04202a;margin-left:6px;font-weight:700}
.sig{display:inline-flex;gap:1px;align-items:flex-end;height:11px;margin-left:6px;vertical-align:-1px}
.sig b{width:3px;background:#3a4c74;border-radius:1px}.sig b.a{background:var(--accent)}
.chk{display:flex;align-items:center;gap:10px;margin:12px 0}
.msg{font-size:13px;margin:8px 0 0;color:var(--muted);min-height:1em}
.msg.ok{color:var(--ok)}.msg.err{color:var(--bad)}
.state{margin:0 0 6px;font-size:14px}
.hint{font-size:13px;color:var(--muted);margin:12px 0 0}
.banner{background:#1d3260;border:1px solid #2f4d8a;border-radius:var(--r);padding:12px 14px;font-size:14px}
dl.info{display:grid;grid-template-columns:auto 1fr;gap:4px 14px;margin:0 0 6px;font-size:14px}
dl.info dt{color:var(--muted)}dl.info dd{margin:0;word-break:break-all}
progress{width:100%;height:8px;accent-color:var(--accent)}
@media(pointer:coarse){button,a.btn,.item{min-height:44px}.viewsw button,.zoom button{min-height:36px}input[type=checkbox]{width:22px;height:22px}}
/* налаштування на ПК - дві колонки карток */
@container (min-width:1000px){main.set{max-width:1120px;display:block;column-count:2;column-gap:14px}
 main.set>*{margin:0 0 14px}main.set>*:not(#bmsBox){break-inside:avoid}main.set>.banner{column-span:all}
 main.set #bmsBox>*{break-inside:avoid;margin-bottom:14px}}
)CSS";

static const char INDEX_HTML[] = R"HTML(<!doctype html>
<html lang="uk"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1,viewport-fit=cover">
<meta name="theme-color" content="#0d1524">
<link rel="icon" href="/icon.svg" type="image/svg+xml" sizes="any"><link rel="icon" href="/favicon.png" type="image/png" sizes="32x32"><link rel="apple-touch-icon" href="/apple-touch-icon.png"><title>JK BMS</title>
)HTML" CSS_LINK I18N_LINK ZOOM_JS R"HTML(</head>
<body class="stale">
<header class="top">
  <div><div class="dev" id="devName">JK BMS</div><div class="sub" id="devSub">Очікую дані</div></div>
  <div class="hc"><nav class="tabs"><a href="/" class="on">Статус</a><a href="/stats">Статистика</a><a href="/settings">Налаштування</a></nav><div class="zoom" role="group" aria-label="Масштаб сторінки"><button type="button" id="zm" aria-label="Зменшити">−</button><button type="button" class="zv" id="zv">Екран</button><button type="button" id="zp" aria-label="Збільшити">+</button></div></div>
  <div class="link" id="link"><i></i><span id="linkTxt">Підключення…</span></div>
</header>
<main class="dash">
  <div class="tools">
    <div class="viewsw" id="viewsw" hidden role="group" aria-label="Вигляд">
      <button type="button" data-v="side">Поруч</button><button type="button" data-v="tabs">Окремо</button>
    </div>
  </div>
  <div class="side" id="side" hidden></div>
  <nav class="bats" id="bats" hidden></nav>
  <div class="col c1">
    <section class="card pack live">
      <div class="batt"><div class="fill" id="fill"></div><div class="soc num"><b id="soc">--</b><span>%</span></div></div>
      <div class="flow num"><span id="flowTxt">Спокій</span><b id="flowVal">—</b></div>
    </section>
    <section class="sw live">
      <div class="pill" id="swChg"><i></i>Заряд</div>
      <div class="pill" id="swDis"><i></i>Розряд</div>
      <div class="pill" id="swBal"><i></i>Баланс</div>
    </section>
    <section class="kv live" id="kv"></section>
  </div>
  <div class="col">
    <section class="card live">
      <h2><span>Комірки</span><span class="num" id="cellsInfo"></span></h2>
      <div class="cells" id="cells"></div>
      <p class="empty" id="empty">Очікую дані від BMS.</p>
      <div class="legend" id="legend" hidden><span><i style="background:var(--bad)"></i>Максимум</span><span><i style="background:var(--cold)"></i>Мінімум</span><span id="legR">Нижній рядок: опір дроту балансування</span></div>
    </section>
    <section class="card" id="alarmsBox" hidden>
      <h2><span>Сповіщення BMS</span></h2>
      <ul class="alarms" id="alarms"></ul>
    </section>
  </div>
</main>
<script>
i18nDom();  // статичні тексти сторінки - мовою з налаштувань
const $=id=>document.getElementById(id);
const ERR=["Опір дроту балансування","Перегрів MOSFET","Кількість комірок не збігається з налаштуваннями","",
"Батарея повністю заряджена","Перенапруга батареї","Перевищення струму заряду","Коротке замикання при заряді",
"Перегрів при заряді","Низька температура при заряді","Помилка зв’язку з копроцесором","Низька напруга комірки",
"Низька напруга батареї","Перевищення струму розряду","Коротке замикання при розряді","Перегрів при розряді",
"Несправність MOSFET заряду","Несправність MOSFET розряду","GPS відключено","Змініть пароль BMS",
"Не вдалося увімкнути розряд","Перегрів батареї","Несправність датчика температури","Несправність модуля PL",
"Не вдалося зняти захист від КЗ","Розряд: струмовий захист II","Розряд: струмовий захист III",
"Низька температура при розряді","Віддалене блокування GPS","","",""];
const ERR_UART=["Мала залишкова ємність","Перегрів MOSFET","Перенапруга при заряді","Низька напруга при розряді",
"Перегрів батареї","Перевищення струму заряду","Перевищення струму розряду","Велика різниця напруг комірок",
"Перегрів у боксі батареї","Низька температура батареї","Перенапруга комірки","Низька напруга комірки",
"Захист 309_A","Захист 309_B","",""];
const KV=[["Напруга батареї","v",2,"V","c-v"],["Потужність","p",1,"W","c-p"],["Струм","i",2,"A","c-i"],
["Залишок ємності","cap_rem",1,"Ah","c-v"],["Номінальна ємність","cap_nom",1,"Ah",""],["Цикли","cycles",0,"",""],
["Ємність за цикли","cycle_cap",0,"Ah",""],["Середня комірка","cavg",3,"V","c-v"],
["Різниця напруг","cdelta",3,"V","c-d"],["Струм балансування","bal_i",3,"A",""],["Температура MOS","t_mos",1,"°C","c-t"],
["Температура T1","t1",1,"°C","c-t"],["Температура T2","t2",1,"°C","c-t"],["Стан батареї (SOH)","soh",0,"%",""],
["Час до розряду","eta",null,"",""],["Загальний час роботи","rt",null,"",""],
["Від батареї сьогодні","t_dis",null,"",""],["Віддано сьогодні","e_out",null,"kWh","c-p"]];
const kvEl={},kvLbl={},kvBox={};
KV.forEach(([l,k,d,u,c])=>{const e=document.createElement("div");
 e.innerHTML=`<span>${T(l)}</span><b class="num ${c}"><em>—</em>${u?`<small>${u}</small>`:""}</b>`;
 $("kv").appendChild(e);kvEl[k]=e.querySelector("em");kvLbl[k]=e.querySelector("span");kvBox[k]=e});
kvFit();
function hm(h){if(!isFinite(h)||h<=0)return"—";const m=Math.round(h*60),d=Math.floor(m/1440),hh=Math.floor(m%1440/60);
 return d?T("{0} д {1} год",d,hh):T("{0} год {1} хв",hh,m%60)}
let cellEls=[],cur=0,timer=0,seq=0;
const store={get(){try{return localStorage.getItem("bat")}catch(e){return null}},set(v){try{localStorage.setItem("bat",v)}catch(e){}}};
{const m=location.hash.match(/^#b(\d)$/);cur=m?+m[1]-1:(+store.get()||0)}
function selectBat(b){if(b===cur)return;cur=b;store.set(b);history.replaceState(null,"","#b"+(b+1));
 buildCells(0);document.body.classList.add("stale");clearTimeout(timer);poll()}
function renderTabs(list){
 const en=list.map((x,k)=>({...x,k})).filter(x=>x.en),nav=$("bats");
 if(en.length&&!en.some(x=>x.k===cur)){selectBat(en[0].k);return false}
 nav.hidden=en.length<2;if(nav.hidden)return true;
 if(nav.children.length!==en.length){nav.innerHTML="";en.forEach(x=>{const e=document.createElement("button");e.type="button";
  e.className="bat";e.dataset.k=x.k;e.innerHTML='<i></i><span></span><b class="num"></b>';e.onclick=()=>selectBat(x.k);nav.appendChild(e)})}
 en.forEach((x,n)=>{const e=nav.children[n];e.dataset.k=x.k;e.onclick=()=>selectBat(x.k);
  e.className="bat"+(x.k===cur?" on":"")+(x.online?" online":"");e.setAttribute("aria-pressed",x.k===cur);
  e.querySelector("span").textContent=x.name;e.querySelector("b").textContent=x.soc!==undefined?x.soc+"%":"—"});
 return true}
function buildCells(n){const box=$("cells");box.innerHTML="";cellEls=[];
 for(let k=0;k<n;k++){const e=document.createElement("div");e.className="cell";
  e.innerHTML=`<span class="n">${String(k+1).padStart(2,"0")}</span><b class="v num">—</b><span class="r num">—</span>`;
  box.appendChild(e);cellEls.push(e)}}
function setLink(cls,t){$("link").className="link "+cls;$("linkTxt").textContent=t}
function render(d){
 if(d.b!==cur)return;
 if(!renderTabs(d.list||[]))return;
 const multi=!$("bats").hidden;
 document.body.classList.toggle("stale",!d.online);
 $("devName").textContent=multi?d.name:(d.model||"JK BMS");
 $("devSub").textContent=d.model?(multi?d.model+", ":"")+`HW ${d.hw}, SW ${d.sw}`:(multi&&d.addr?d.addr:T("Очікую дані"));
 document.title=multi?d.name:(d.model||"JK BMS");
 if(d.online)setLink("on",T("BMS на зв’язку"));else setLink("off",d.state||T("Немає зв’язку"));
 if(!d.has_data){kvFit();if(cellEls.length)buildCells(0);$("legend").hidden=true;$("alarmsBox").hidden=true;$("empty").hidden=false;$("empty").innerHTML=T('Очікую дані від BMS ({0}). Якщо BMS не знаходиться автоматично, оберіть її в <a href="/settings">налаштуваннях</a>.',d.state);return}
 $("empty").hidden=true;$("legend").hidden=false;
 const soc=d.soc,i=+d.i;
 $("soc").textContent=soc;const f=$("fill");f.style.width=Math.max(0,Math.min(100,soc))+"%";
 // стан - за потужністю: у смузі ±idle_w (20 Вт) батарея вважається у спокої
 const pw=+d.p,idleW=(d.today&&d.today.idle_w)||20,chg=pw>=idleW,dis=pw<=-idleW;
 f.className="fill"+(soc<20?" low":soc<50?" mid":"")+(chg?" chg":"");
 $("flowTxt").textContent=T(chg?"Заряджання":dis?"Розряджання":"Спокій");
 $("flowVal").textContent=`${Math.abs(i).toFixed(2)} A, ${Math.abs(+d.p).toFixed(0)} W`;
 $("swChg").classList.toggle("on",d.chg);$("swDis").classList.toggle("on",d.dis);$("swBal").classList.toggle("on",d.bal);
 // через UART частини полів немає (SOH, струм балансування) - ховаємо їх клітинки
 KV.forEach(([l,k,dec])=>{if(dec===null)return;const has=d[k]!==undefined;kvBox[k].hidden=!has;if(has)kvEl[k].textContent=(+d[k]).toFixed(dec)});
 kvFit();
 const td=d.today||{};
 kvEl.t_dis.textContent=!td.valid?"—":td.dis_s>=60?hm(td.dis_s/3600):T("0 хв");
 kvEl.e_out.textContent=td.valid?(td.out_wh/1000).toFixed(2):"—";
 const cr=+d.cap_rem,cn=+d.cap_nom;
 kvLbl.eta.textContent=T(chg?"Час до повного заряду":"Час до розряду");
 kvEl.eta.textContent=dis?hm(cr/-i):chg?hm((cn-cr)/i):"—";
 const s=d.runtime||0;kvEl.rt.textContent=T("{0} д {1} год",Math.floor(s/86400),Math.floor(s%86400/3600));
 const cells=d.cells||[];if(cells.length!==cellEls.length)buildCells(cells.length);
 const spread=+d.cdelta>0.0005,hasR=cells.length&&cells[0].length>1;
 $("legR").hidden=!hasR;
 cells.forEach((c,k)=>{const e=cellEls[k];e.querySelector(".v").textContent=(+c[0]).toFixed(3)+" V";
  const r=e.querySelector(".r");r.hidden=!hasR;if(hasR)r.textContent=(+c[1]).toFixed(3)+" Ω";
  e.classList.toggle("max",spread&&k+1===d.imax);e.classList.toggle("min",spread&&k+1===d.imin)});
 $("cellsInfo").textContent=T("{0} шт., Δ {1} мВ",cells.length,(+d.cdelta*1000).toFixed(0));
 const box=$("alarms");box.innerHTML="";
 const al=alarms(d);al.forEach(a=>{const li=document.createElement("li");li.textContent=a.t;if(a.info)li.className="info";box.appendChild(li)});
 $("alarmsBox").hidden=!al.length;
}
// неповний останній рядок параметрів (2 стовпці на телефоні, 4 на ПК; через UART полів менше) -
// остання клітинка розтягується до кінця рядка, без порожньої діри в сітці
function kvFit(){const vis=KV.map(x=>kvBox[x[1]]).filter(e=>!e.hidden);if(!vis.length)return;
 const cols=getComputedStyle($("kv")).gridTemplateColumns.split(" ").length||2,rem=vis.length%cols;
 vis.forEach((e,n)=>{e.style.gridColumn=n===vis.length-1&&rem?`span ${cols-rem+1}`:""})}
addEventListener("resize",()=>{clearTimeout(kvFit.t);kvFit.t=setTimeout(kvFit,150)});
zoomBar();  // панель «− Екран +» (спільна, з ZOOM_JS)
function alarms(d){const out=[],uart=d.src==="uart",tbl=uart?ERR_UART:ERR;
 for(let b=0;b<(uart?16:32);b++)if((d.errors>>>b)&1)out.push({t:tbl[b]?T(tbl[b]):T("Невідома помилка, біт {0}",b),info:!uart&&b===4});
 return out}

// ---- Режим «Поруч»: усі увімкнені батареї одночасно ----
const vstore={get(){try{return localStorage.getItem("view")}catch(e){return null}},set(v){try{localStorage.setItem("view",v)}catch(e){}}};
let view=vstore.get()||"side";
document.querySelectorAll("#viewsw button").forEach(b=>b.onclick=()=>{if(view===b.dataset.v)return;view=b.dataset.v;vstore.set(view);
 if(view==="tabs")buildCells(0);clearTimeout(timer);poll()});
const sideEls={};
function sideCol(k){
 if(sideEls[k])return sideEls[k];
 const c=document.createElement("section");c.className="card";
 c.innerHTML=`<button type="button" class="bh" title="Відкрити детально"><i></i><b></b></button>
 <div class="mgrid"><div>
 <div class="mbatt"><div class="fill"></div><div class="soc num"><b>--</b><span>%</span></div></div>
 <div class="mflow num"><span data-f="flow">—</span><b data-f="fv">—</b></div>
 <div class="mchips"><span class="mchip" data-f="chg">Заряд</span><span class="mchip" data-f="dis">Розряд</span><span class="mchip bal" data-f="bal">Баланс</span></div>
 <div class="mkv num">
  <div><span>Напруга</span><b data-f="v">—</b></div><div><span>Струм</span><b data-f="i">—</b></div>
  <div><span>Залишок</span><b data-f="cap">—</b></div><div><span data-f="etaL">До розряду</span><b data-f="eta">—</b></div>
  <div><span>Δ комірок</span><b data-f="delta">—</b></div><div><span>Комірки</span><b data-f="mm">—</b></div>
  <div><span>Темп.</span><b data-f="t">—</b></div>
  <h3>Сьогодні</h3>
  <div><span>Від батареї</span><b data-f="tdis">—</b></div><div><span>Віддано</span><b data-f="eout">—</b></div>
 </div>
 <p class="mwait" data-f="wait" hidden></p></div>
 <div><div class="mcells num" data-f="cells"></div><div data-f="al"></div></div></div>`;
 i18nDom(c);
 c.querySelector(".bh").onclick=()=>{view="tabs";vstore.set(view);cur=k;store.set(k);history.replaceState(null,"","#b"+(k+1));
  buildCells(0);clearTimeout(timer);poll()};
 const q=f=>c.querySelector(`[data-f="${f}"]`),o={c,q,cells:[]};
 sideEls[k]=o;return o}
function renderSide(all){
 const box=$("side");box.style.setProperty("--n",all.length);box.className="side n"+Math.min(all.length,3);
 const keys=all.map(d=>d.b);
 Object.keys(sideEls).forEach(k=>{if(!keys.includes(+k)){sideEls[k].c.remove();delete sideEls[k]}});
 all.forEach(d=>{const o=sideEls[d.b]||sideCol(d.b),q=o.q;if(o.c.parentNode!==box||box.children[keys.indexOf(d.b)]!==o.c)box.insertBefore(o.c,box.children[keys.indexOf(d.b)]||null);
  o.c.classList.toggle("stale",!d.online);
  const h=o.c.querySelector(".bh");h.classList.toggle("on",!!d.online);h.querySelector("b").textContent=d.name;
  q("wait").hidden=!!d.has_data;
  if(!d.has_data){q("wait").textContent=T("Очікую дані від BMS ({0}).",d.state);return}
  const soc=d.soc,i=+d.i,pw=+d.p,idleW=(d.today&&d.today.idle_w)||20,chg=pw>=idleW,dis=pw<=-idleW;
  o.c.querySelector(".soc b").textContent=soc;const f=o.c.querySelector(".fill");f.style.width=Math.max(0,Math.min(100,soc))+"%";
  f.className="fill"+(soc<20?" low":soc<50?" mid":"")+(chg?" chg":"");
  q("flow").textContent=T(chg?"Заряджання":dis?"Розряджання":"Спокій");q("fv").textContent=`${Math.abs(pw).toFixed(0)} W`;
  q("chg").classList.toggle("on",d.chg);q("dis").classList.toggle("on",d.dis);q("bal").classList.toggle("on",d.bal);
  q("v").textContent=(+d.v).toFixed(2)+" V";q("i").textContent=i.toFixed(2)+" A";
  q("cap").textContent=(+d.cap_rem).toFixed(0)+" / "+(+d.cap_nom).toFixed(0)+" Ah";
  const cr=+d.cap_rem,cn=+d.cap_nom;q("etaL").textContent=T(chg?"До заряду":"До розряду");
  const eh=dis?cr/-i:chg?(cn-cr)/i:NaN;q("eta").textContent=isFinite(eh)&&eh>0?hmm(eh*3600):"—";
  q("delta").textContent=(+d.cdelta*1000).toFixed(0)+" "+T("мВ");
  q("mm").textContent=(+d.cmin).toFixed(3)+"–"+(+d.cmax).toFixed(3);
  q("t").textContent=[d.t_mos,d.t1,d.t2].map(x=>(+x).toFixed(0)).join(" / ")+" °C";
  const td=d.today||{};q("tdis").textContent=td.valid?hmm(td.dis_s):"—";q("eout").textContent=td.valid?(td.out_wh/1000).toFixed(2)+" kWh":"—";
  const cells=d.cells||[],cb=q("cells"),spread=+d.cdelta>0.0005;
  if(o.cells.length!==cells.length){cb.innerHTML="";o.cells=cells.map((c,n)=>{const e=document.createElement("div");e.className="cm";
   e.innerHTML=`<span>${String(n+1).padStart(2,"0")}</span><b></b>`;cb.appendChild(e);return e})}
  cells.forEach((c,n)=>{const e=o.cells[n];e.querySelector("b").textContent=(+c[0]).toFixed(3);
   e.classList.toggle("max",spread&&n+1===d.imax);e.classList.toggle("min",spread&&n+1===d.imin)});
  q("al").innerHTML=alarms(d).map(a=>`<p class="malarm">${a.t}</p>`).join("")});
 const off=all.filter(d=>!d.online);
 document.body.classList.toggle("stale",false);
 $("devName").textContent=T("Батареї");$("devSub").textContent=all.map(d=>`${d.name} ${d.has_data?d.soc+"%":"—"}`).join(", ");
 document.title="JK BMS";
 if(!off.length)setLink("on",T("Усі BMS на зв’язку"));else setLink("off",off.map(d=>`${d.name}: ${d.state}`).join(", "))}
function hmm(sec){sec=Math.round(sec||0);return Math.floor(sec/3600)+":"+String(Math.floor(sec%3600/60)).padStart(2,"0")}
const getJson=u=>fetch(u,{cache:"no-store"}).then(r=>r.json());
function setMode(side,count){
 const sw=$("viewsw");sw.hidden=count<2;
 sw.querySelectorAll("button").forEach(b=>b.classList.toggle("on",b.dataset.v===(side?"side":"tabs")));
 document.body.classList.toggle("sidemode",side);$("side").hidden=!side}
async function poll(){
 const my=++seq;
 try{
  if(view==="side"){
   // один запит на всі батареї замість окремого на кожну
   const a=await getJson("/api/all");if(my!==seq)return;
   const en=(a.list||[]).filter(x=>x.en),bats=a.bats||[];
   if(en.length>1){setMode(true,en.length);renderSide(bats)}
   else{setMode(false,en.length);const d=bats.find(x=>x.b===cur)||bats[0];if(d){cur=d.b;d.list=a.list;render(d)}}
  }else{
   const d=await getJson("/api/data?b="+cur);if(my!==seq)return;
   setMode(false,(d.list||[]).filter(x=>x.en).length);render(d)}
  window.fitReady&&fitReady();  // «Вмістити в екран»: міряти висоту після першої відповіді плати
 }catch(e){if(my===seq){document.body.classList.add("stale");setLink("off",T("Немає зв’язку з пристроєм"))}}
 // поки сторінка не на екрані (інша вкладка, телефон заблоковано) - плату не опитуємо
 if(my===seq&&!document.hidden)timer=setTimeout(poll,1000)}
document.addEventListener("visibilitychange",()=>{if(!document.hidden){clearTimeout(timer);poll()}});
poll();
</script></body></html>)HTML";

static const char SETTINGS_HTML[] = R"HTML(<!doctype html>
<html lang="uk"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1,viewport-fit=cover">
<meta name="theme-color" content="#0d1524">
<link rel="icon" href="/icon.svg" type="image/svg+xml" sizes="any"><link rel="icon" href="/favicon.png" type="image/png" sizes="32x32"><link rel="apple-touch-icon" href="/apple-touch-icon.png"><title>Налаштування JK BMS</title>
)HTML" CSS_LINK I18N_LINK ZOOM_JS R"HTML(</head>
<body>
<header class="top"><div><div class="dev">Налаштування</div><div class="sub" id="hdrSub"></div></div>
<div class="hc"><nav class="tabs"><a href="/">Статус</a><a href="/stats">Статистика</a><a href="/settings" class="on">Налаштування</a></nav><div class="zoom" role="group" aria-label="Масштаб сторінки"><button type="button" id="zm" aria-label="Зменшити">−</button><button type="button" class="zv" id="zv">Екран</button><button type="button" id="zp" aria-label="Збільшити">+</button></div></div></header>
<main class="narrow set">
<div class="tools"></div>
<div class="banner" id="banner" hidden></div>

<section class="card">
  <h2>Мова / Language</h2>
  <label class="f"><span>Мова інтерфейсу</span><select id="lSel"><option value="uk">Українська</option><option value="en">English</option></select></label>
  <p class="msg" id="lMsg"></p>
</section>

<section class="card">
  <h2>Wi-Fi</h2>
  <p class="state" id="wState">…</p>
  <form id="wForm" autocomplete="off">
    <div class="list" id="wList"></div>
    <button type="button" id="wScan">Знайти мережі</button>
    <label class="f"><span>Назва мережі (SSID)</span><input id="wSsid" maxlength="32" required></label>
    <label class="f"><span>Пароль</span><input id="wPass" type="password" maxlength="63" autocomplete="new-password"></label>
    <label class="chk"><input type="checkbox" id="wShow">Показати пароль</label>
    <button class="pri">Зберегти і підключитися</button>
    <p class="msg" id="wMsg"></p>
  </form>
  <p class="hint" data-i18n="hWifi">Якщо пристрій не зможе підключитися до мережі, він увімкне відкриту точку доступу
  «<b id="apName"></b>», сторінка налаштувань буде за адресою 192.168.4.1. Утримання кнопки BOOT 5 секунд
  стирає налаштування Wi-Fi.</p>
</section>

<div id="bmsBox"></div>
<p class="hint" id="bmsHint">Поки ESP32 підключений до BMS, додаток JK на телефоні не зможе з нею з’єднатися — BMS приймає лише одне BLE-підключення.
Автопошук бере найближчу JK BMS, яку ще не вибрано для іншої батареї, і запам’ятовує її адресу.</p>

<section class="card">
  <h2>MQTT</h2>
  <p class="state" id="mState">…</p>
  <form id="mForm" autocomplete="off">
    <label class="chk"><input type="checkbox" id="mEn">Надсилати дані через MQTT</label>
    <fieldset id="mFields">
      <div class="row">
        <label class="f" style="flex:3 1 200px"><span>Сервер</span><input id="mHost" placeholder="192.168.1.10"></label>
        <label class="f" style="flex:1 1 90px"><span>Порт</span><input id="mPort" type="number" min="1" max="65535"></label>
      </div>
      <div class="row">
        <label class="f"><span>Користувач</span><input id="mUser"></label>
        <label class="f"><span>Пароль</span><input id="mPass" type="password" autocomplete="new-password"></label>
      </div>
      <div class="row">
        <label class="f" style="flex:3 1 200px"><span>Базовий топік</span><input id="mBase"></label>
        <label class="f" style="flex:1 1 90px"><span>Період, с</span><input id="mInt" type="number" min="1" max="3600"></label>
      </div>
      <label class="chk"><input type="checkbox" id="mHa">Home Assistant MQTT Discovery</label>
      <label class="f"><span>Префікс discovery</span><input id="mPfx"></label>
    </fieldset>
    <button class="pri">Зберегти</button>
    <p class="msg" id="mMsg"></p>
  </form>
</section>

<section class="card">
  <h2>Вигляд на цьому пристрої</h2>
  <label class="f"><span>Масштаб сторінок</span><select id="zSel"></select></label>
  <p class="hint">«Вмістити в екран»: на ПК сторінки «Статус» і «Статистика» масштабуються так, щоб уся
  сторінка вміщалась у вікно без прокрутки (80–200&nbsp;%), — зручно для монітора чи планшета як табло.
  Налаштування — 100&nbsp;%, на екранах ширших за Full HD більші. На телефоні — 100&nbsp;%.
  Зберігається в браузері: на кожному пристрої свій. Те саме — кнопками − / + на «Статусі» і «Статистиці».</p>
</section>

<section class="card">
  <h2>Перенесення статистики</h2>
  <p class="hint" style="margin-top:0">Копія містить усю статистику: підсумки діб, переходи заряд/розряд, поточну добу
  й лічильники енергії. Так статистику можна перенести на іншу плату (наприклад, з ESP32-C3 на ESP32-S3) або
  зберегти резервну копію.</p>
  <div class="btns"><a class="btn" href="/api/backup" download>Завантажити копію</a></div>
  <form id="rForm">
    <label class="f"><span>Відновити з файлу копії (*.jkstats)</span><input type="file" id="rFile" accept=".jkstats"></label>
    <button>Відновити</button>
    <p class="msg" id="rMsg"></p>
  </form>
  <p class="hint">Записи з копії додаються до наявних: дублікати відкидаються, а доба, яку записали обидві плати,
  сумується. Батарея 1 з копії стає батареєю 1 тут, батарея 2 — батареєю 2. Поточна доба й лічильники енергії
  додаються до поточних, тому ту саму копію можна відновити лише один раз.</p>
</section>

<section class="card">
  <h2>Система</h2>
  <dl class="info num" id="sysInfo"></dl>
  <form id="sForm">
    <label class="f"><span>Ім’я пристрою в мережі (hostname, mDNS)</span><input id="sHost" maxlength="31" pattern="[A-Za-z0-9\-]+"></label>
    <label class="f"><span>Потужність передавача Wi-Fi</span><select id="sTx">
      <option value="28">7 дБм</option><option value="34">8,5 дБм (рекомендовано для ESP32-C3 SuperMini)</option>
      <option value="44">11 дБм</option><option value="52">13 дБм</option><option value="60">15 дБм</option>
      <option value="68">17 дБм</option><option value="78">19,5 дБм (максимум)</option></select></label>
    <p class="hint">Якщо плата не підключається до роутера або часто відпадає, залиште 8,5 дБм: на повній потужності
    ESP32-C3 SuperMini часто працює нестабільно. Більшу потужність варто пробувати лише на інших платах.</p>
    <div class="btns"><button class="pri">Зберегти і перезавантажити</button></div>
    <p class="msg" id="sMsg"></p>
  </form>
  <form id="oForm">
    <label class="f"><span>Оновлення прошивки (файл …-ota.bin або firmware.bin)</span><input type="file" id="oFile" accept=".bin"></label>
    <progress id="oBar" max="100" value="0" hidden></progress>
    <button>Завантажити прошивку</button>
    <p class="msg" id="oMsg"></p>
  </form>
  <div class="btns"><button type="button" id="reboot">Перезавантажити</button><button type="button" class="danger" id="reset">Скинути всі налаштування</button></div>
  <p class="hint" data-i18n="hRaw">Сирі кадри для діагностики протоколу: <span id="rawLinks"></span>. <a href="/api/data" target="_blank">JSON з даними</a>.</p>
</section>
</main>
<script>
i18nDom();
const $=id=>document.getElementById(id);
const sleep=ms=>new Promise(r=>setTimeout(r,ms));
const esc=s=>String(s).replace(/[&<>"']/g,c=>({"&":"&amp;","<":"&lt;",">":"&gt;",'"':"&quot;","'":"&#39;"}[c]));
async function api(u,data){
 try{const r=await fetch(u,data?{method:"POST",body:new URLSearchParams(data)}:{cache:"no-store"});
  const j=await r.json().catch(()=>({}));if(!r.ok&&j.ok===undefined)return{ok:false,msg:T("Помилка {0}",r.status)};return j}
 catch(e){return{ok:false,msg:T("Пристрій не відповідає")}}}
function msg(id,j){const e=$(id);e.textContent=j.msg||"";e.className="msg "+(j.ok?"ok":"err")}
function sig(r){const n=r>-55?4:r>-67?3:r>-75?2:1;let s='<i class="sig">';
 for(let k=1;k<=4;k++)s+=`<b class="${k<=n?"a":""}" style="height:${2+k*2}px"></b>`;return s+"</i>"}
function dur(s){const d=Math.floor(s/86400),h=Math.floor(s%86400/3600),m=Math.floor(s%3600/60);return(d?T("{0} д",d)+" ":"")+T("{0} год {1} хв",h,m)}
let cfg={},timeSent=false;

async function load(){
 cfg=await api("/api/config");if(cfg.ok===false)return;
 $("apName").textContent=cfg.ap_ssid;
 $("wSsid").value=cfg.wifi_ssid||"";
 $("wPass").placeholder=cfg.wifi_has_pass?T("Збережений пароль (без змін)"):"";
 buildBms(cfg.bms||[]);
 $("mEn").checked=cfg.mqtt_en;$("mHost").value=cfg.mqtt_host||"";$("mPort").value=cfg.mqtt_port||1883;
 $("mUser").value=cfg.mqtt_user||"";$("mPass").placeholder=cfg.mqtt_has_pass?T("Збережений пароль (без змін)"):"";
 $("mBase").value=cfg.mqtt_base||"";$("mInt").value=cfg.mqtt_int||5;$("mHa").checked=cfg.ha;$("mPfx").value=cfg.ha_prefix||"";
 $("sHost").value=cfg.host||"";$("sTx").value=cfg.wifi_tx||34;$("lSel").value=cfg.lang||"uk";
 $("mFields").disabled=!$("mEn").checked;
 status()}

async function status(){
 const s=await api("/api/status");if(!s.wifi)return;
 const w=s.wifi,m=s.mqtt,bl=s.ble||[];
 $("hdrSub").textContent=w.connected?`${w.host}.local, ${w.ip}`:T("Точка доступу {0}",w.ap_ssid);
 const bn=$("banner");
 if(w.ap){bn.hidden=false;bn.textContent=w.connected
   ?T("Підключено до мережі «{0}», адреса {1} (або http://{2}.local). Точка доступу скоро вимкнеться.",w.ssid,w.ip,w.host)
   :w.ssid&&w.reason?T("Не вдалося підключитися до «{0}»: {1}. Плата повторює спробу щохвилини; можна перевірити пароль або обрати іншу мережу нижче.",w.ssid,w.reason)
   :T("Пристрій працює як точка доступу «{0}». Оберіть свою мережу Wi-Fi нижче, щоб підключити його.",w.ap_ssid)}
 else bn.hidden=true;
 $("wState").textContent=w.connected?T("Підключено до «{0}», {1}, сигнал {2} dBm",w.ssid,w.ip,w.rssi)
   :w.ssid?T("Немає підключення до «{0}»",w.ssid)+(w.reason?T(": {0} (код {1})",w.reason,w.reason_code):""):T("Мережу ще не налаштовано");
 bl.forEach((b,i)=>{const e=Q(i,"state");if(!e)return;
  e.textContent=b.iface==="uart"?b.state+(b.en?`, UART RX ${b.rx}, TX ${b.tx}`+(b.timeouts?T(", без відповіді {0} раз",b.timeouts):""):"")
   :b.state+(b.en&&b.addr?`, ${b.addr}`:"")+(b.connected?T(", {0} dBm, протокол {1}",b.rssi,b.proto):"")+(b.en&&b.auto?T(" (автопошук)"):"")});
 const tm=s.time||{},st=s.storage||{};
 if(tm.valid===false&&!timeSent){timeSent=true;api("/api/time",{ms:Date.now()})}
 $("mState").textContent=T("Стан: {0}",m.state)+(m.connected?T(", топік {0}/…",m.base):"");
 $("sysInfo").innerHTML=`<dt>${T("Прошивка")}</dt><dd>${esc(s.fw)}${s.board?" ("+esc(s.board)+")":""}</dd><dt>ID</dt><dd>${esc(s.id)}</dd>`+
  `<dt>${T("Час роботи")}</dt><dd>${dur(s.uptime)}</dd><dt>${T("Вільна пам’ять")}</dt><dd>${s.heap_min?T("{0} КБ (мінімум {1}, найбільший блок {2} КБ)",Math.round(s.heap/1024),Math.round(s.heap_min/1024),Math.round(s.heap_block/1024)):T("{0} КБ",Math.round(s.heap/1024))}</dd>`+
  (s.psram?`<dt>PSRAM</dt><dd>${T("{0} МБ, вільно {1} МБ",(s.psram/1048576).toFixed(0),(s.psram_free/1048576).toFixed(1))}</dd>`:"")+
  `<dt>${T("Час")}</dt><dd>${tm.valid?esc(tm.local)+(tm.browser?T(" (з браузера)"):""):T("не синхронізовано")}</dd>`+
  `<dt>${T("Статистика")}</dt><dd>${st.fs?T("днів {0}, переходів {1}, флеш {2} з {3} КБ",st.days||0,st.events||0,Math.round(st.used/1024),Math.round(st.total/1024)):T("флеш недоступний")}</dd>`+
  bl.map((b,i)=>b.en?`<dt>${esc(bmsName(i))}</dt><dd>${T("кадрів {0}, помилок CRC {1}",b.frames,b.crc_err)}</dd>`:"").join("")}

$("wShow").onchange=e=>$("wPass").type=e.target.checked?"text":"password";
$("mEn").onchange=e=>$("mFields").disabled=!e.target.checked;

$("wScan").onclick=async()=>{
 const btn=$("wScan"),L=$("wList");btn.disabled=true;btn.textContent=T("Пошук мереж…");L.innerHTML="";
 let j=await api("/api/wifi/scan?start=1"),n=0;
 while(j.running&&n++<20){await sleep(1000);j=await api("/api/wifi/scan")}
 btn.disabled=false;btn.textContent=T("Знайти мережі");
 if(!j.networks||!j.networks.length){L.innerHTML='<p class="msg">'+T("Мереж не знайдено. Спробуйте ще раз.")+'</p>';return}
 j.networks.forEach(w=>{const e=document.createElement("button");e.type="button";e.className="item";
  e.innerHTML=`<span>${esc(w.ssid)}</span><small>${T(w.open?"відкрита":"захищена")}, ${w.rssi} dBm${sig(w.rssi)}</small>`;
  e.onclick=()=>{L.querySelectorAll(".item").forEach(x=>x.classList.remove("sel"));e.classList.add("sel");
   $("wSsid").value=w.ssid;$("wPass").value="";if(!w.open)$("wPass").focus()};
  L.appendChild(e)})};

$("wForm").onsubmit=async e=>{e.preventDefault();
 const ssid=$("wSsid").value.trim(),pass=$("wPass").value,d={ssid};
 if(pass||ssid!==cfg.wifi_ssid)d.pass=pass;
 const j=await api("/api/config/wifi",d);msg("wMsg",j);
 if(j.ok)$("wMsg").textContent=j.msg+" "+T("Після підключення інтерфейс буде за адресою http://{0}.local або за IP-адресою, яку видасть роутер. Якщо підключитися не вдасться, знову з’явиться точка доступу «{1}».",cfg.host,cfg.ap_ssid)};

const PROTO='<option value="0">Автоматично</option><option value="1">JK02_24S (BMS з HW до 11.x)</option><option value="2">JK02_32S (HW 11.x і новіші)</option>';
const Q=(i,k)=>document.querySelector(`#bms${i} [data-k="${k}"]`);
let PINS="";
const bmsName=i=>(cfg.bms&&cfg.bms[i]&&cfg.bms[i].name)||T("Батарея {0}",i+1);
function buildBms(list){
 PINS=(cfg.uart_pins||[]).map(p=>`<option value="${p}">GPIO ${p}</option>`).join("");
 const box=$("bmsBox");box.innerHTML="";const multi=list.length>1;
 list.forEach((b,i)=>{const sec=document.createElement("section");sec.className="card";sec.id="bms"+i;
  sec.innerHTML=`<h2>${multi?T("Батарея {0}",i+1):"BMS"}</h2><p class="state" data-k="state">…</p><form>
  ${i>0?'<label class="chk"><input type="checkbox" data-k="en">Підключати цю батарею</label>':""}
  <fieldset data-k="fs">
   ${multi?'<label class="f"><span>Назва (вкладка на головній, пристрій у Home Assistant)</span><input data-k="name" maxlength="32"></label>':""}
   <label class="f"><span>Підключення</span><select data-k="iface"><option value="0">Bluetooth</option><option value="1">UART (порт GPS)</option></select></label>
   <div data-k="ble">
   <div class="list" data-k="list"></div><button type="button" data-k="scan">Знайти BMS поруч</button>
   <label class="f"><span>MAC-адреса BMS (порожньо — автопошук)</span><input data-k="mac" placeholder="aa:bb:cc:dd:ee:ff" maxlength="17"></label>
   <input type="hidden" data-k="type" value="0">
   <label class="f"><span>Протокол</span><select data-k="proto">${PROTO}</select></label>
   </div>
   <div data-k="uart" hidden>
    <div class="row"><label class="f"><span>RX плати (до TX BMS)</span><select data-k="rx">${PINS}</select></label>
    <label class="f"><span>TX плати (до RX BMS)</span><select data-k="tx">${PINS}</select></label></div>
    <p class="hint">Роз’єм GPS на BMS: TX BMS → RX плати, RX BMS → TX плати, GND → GND. VBAT на плату не подавати, лише на вхід DC-DC.
    Через UART BMS не передає опори дротів, струм балансування і SOH. Зміна підключення застосовується після перезавантаження.</p>
   </div>
  </fieldset>
  <div class="btns"><button class="pri">Зберегти</button><button type="button" data-k="auto">Автопошук</button></div>
  <p class="msg" data-k="msg"></p></form>`;
  i18nDom(sec);box.appendChild(sec);
  if(Q(i,"name"))Q(i,"name").value=b.name||"";
  Q(i,"mac").value=b.mac||"";Q(i,"type").value=b.type||0;Q(i,"proto").value=b.proto||0;
  Q(i,"iface").value=b.iface||0;Q(i,"rx").value=b.rx;Q(i,"tx").value=b.tx;
  const setIf=()=>{const u=Q(i,"iface").value==="1";Q(i,"ble").hidden=u;Q(i,"uart").hidden=!u;Q(i,"auto").hidden=u};
  Q(i,"iface").onchange=setIf;setIf();
  const en=Q(i,"en");if(en){en.checked=b.en;Q(i,"fs").disabled=!b.en;Q(i,"auto").disabled=!b.en;
   en.onchange=()=>{Q(i,"fs").disabled=!en.checked;Q(i,"auto").disabled=!en.checked}}
  Q(i,"scan").onclick=()=>scanBle(i);
  Q(i,"auto").onclick=()=>{Q(i,"mac").value="";Q(i,"type").value=0;sec.querySelector("form").requestSubmit()};
  sec.querySelector("form").onsubmit=async e=>{e.preventDefault();
   const d={b:i,mac:Q(i,"mac").value.trim(),type:Q(i,"type").value,proto:Q(i,"proto").value,
    iface:Q(i,"iface").value,rx:Q(i,"rx").value,tx:Q(i,"tx").value,
    name:Q(i,"name")?Q(i,"name").value.trim():bmsName(i),en:Q(i,"en")?(Q(i,"en").checked?1:0):1};
   const j=await api("/api/config/bms",d);const m=Q(i,"msg");m.textContent=j.msg||"";m.className="msg "+(j.ok?"ok":"err");
   if(j.ok){cfg.bms[i]={...cfg.bms[i],en:!!d.en,name:d.name,mac:d.mac};rawLinks();setTimeout(status,1500)}};
 });
 const last=box.lastElementChild;if(last)last.appendChild($("bmsHint"));
 rawLinks()}
function rawLinks(){const bms=cfg.bms||[];
 $("rawLinks").innerHTML=bms.length>1?bms.map((b,i)=>b.en?`<a href="/api/raw?b=${i}" target="_blank">${esc(b.name)}</a>`:"").filter(Boolean).join(", "):'<a href="/api/raw" target="_blank">BMS</a>'}
async function scanBle(i){
 const btn=Q(i,"scan"),L=Q(i,"list");btn.disabled=true;btn.textContent=T("Пошук BMS…");L.innerHTML="";
 let j=await api("/api/ble/scan?start=1"),n=0;
 while(j.scanning&&n++<15){await sleep(1000);j=await api("/api/ble/scan")}
 btn.disabled=false;btn.textContent=T("Знайти BMS поруч");
 const list=(j.devices||[]);
 if(!list.length){L.innerHTML='<p class="msg">'+T("Пристроїв не знайдено. Перевірте, що BMS увімкнена і телефон від неї відключений.")+'</p>';return}
 list.forEach(x=>{const e=document.createElement("button");e.type="button";e.className="item";
  const own=x.slot===i,other=x.slot>=0&&!own;
  e.innerHTML=`<span>${esc(x.name||T("Без назви"))}${x.jk?'<span class="tag">JK</span>':""}</span><small>${other?esc(bmsName(x.slot))+", ":own?T("вибрано, "):""}${esc(x.addr)}, ${x.rssi} dBm</small>`;
  if(own)e.classList.add("sel");
  e.onclick=()=>{L.querySelectorAll(".item").forEach(y=>y.classList.remove("sel"));e.classList.add("sel");
   Q(i,"mac").value=x.addr;Q(i,"type").value=x.type};
  L.appendChild(e)})}

$("mForm").onsubmit=async e=>{e.preventDefault();
 const d={en:$("mEn").checked?1:0,host:$("mHost").value.trim(),port:$("mPort").value,user:$("mUser").value,
  base:$("mBase").value.trim(),int:$("mInt").value,ha:$("mHa").checked?1:0,ha_prefix:$("mPfx").value.trim()};
 if($("mPass").value)d.pass=$("mPass").value;
 const j=await api("/api/config/mqtt",d);msg("mMsg",j);if(j.ok){$("mPass").value="";setTimeout(status,2500)}};

$("sForm").onsubmit=async e=>{e.preventDefault();msg("sMsg",await api("/api/config/system",{host:$("sHost").value.trim(),tx:$("sTx").value}))};
// масштаб сторінок - лише в цьому браузері, на плату не надсилається
(()=>{const z=window.ZOOM,sel=$("zSel");if(!z)return;
 const fill=()=>{
  sel.innerHTML=`<option value="0">${T("Вмістити в екран (рекомендовано)")}</option>`+z.steps.map(s=>`<option value="${s}"${s>window.ZOOM.max+1e-6?" disabled":""}>${Math.round(s*100)} %</option>`).join("");
  sel.value=window.ZOOM.auto?"0":String(window.ZOOM.v)};
 fill();sel.onchange=()=>setZoom(+sel.value);addEventListener("zoomchange",fill)})();

$("oForm").onsubmit=e=>{e.preventDefault();const f=$("oFile").files[0];if(!f){msg("oMsg",{ok:false,msg:T("Оберіть файл …-ota.bin")});return}
 if(/-full\.bin$/i.test(f.name)){msg("oMsg",{ok:false,msg:T("Це повний образ для першого встановлення. Через веб завантажуйте файл …-ota.bin")});return}
 const x=new XMLHttpRequest(),fd=new FormData(),bar=$("oBar");fd.append("firmware",f,f.name);bar.hidden=false;bar.value=0;
 x.upload.onprogress=ev=>{if(ev.lengthComputable)bar.value=ev.loaded/ev.total*100};
 x.onload=()=>{let j;try{j=JSON.parse(x.responseText)}catch(_){j={ok:x.status==200,msg:T(x.status==200?"Готово":"Помилка оновлення")}}msg("oMsg",j)};
 x.onerror=()=>msg("oMsg",{ok:false,msg:T("Зв’язок перервано під час завантаження")});
 x.open("POST","/update");x.send(fd);msg("oMsg",{ok:true,msg:T("Завантаження… не вимикайте живлення")})};

zoomBar();  // панель «− Екран +» у шапці (спільна, з ZOOM_JS)
$("reboot").onclick=async()=>msg("sMsg",await api("/api/reboot",{}));
// відновлення статистики з копії: файл завантажується, злиття йде на платі, сторінка чекає результат
$("rForm").onsubmit=async e=>{e.preventDefault();const f=$("rFile").files[0];
 if(!f){msg("rMsg",{ok:false,msg:T("Оберіть файл копії (*.jkstats)")});return}
 const fd=new FormData();fd.append("backup",f,f.name);msg("rMsg",{ok:true,msg:T("Завантаження…")});
 let j;try{j=await (await fetch("/api/restore",{method:"POST",body:fd})).json()}catch(_){j={ok:false,msg:T("Зв’язок перервано під час завантаження")}}
 msg("rMsg",j);if(!j.ok)return;
 for(let n=0;n<180;n++){await sleep(1000);const st=await api("/api/restore");
  if(st.busy===false&&st.msg!==undefined){msg("rMsg",{ok:st.ok,msg:st.msg});$("rFile").value="";setTimeout(status,300);return}}};
// мова інтерфейсу - налаштування плати: застосовується одразу, сторінка перезавантажується
$("lSel").onchange=async()=>{const j=await api("/api/config/lang",{lang:$("lSel").value});msg("lMsg",j);if(j.ok)setTimeout(()=>location.reload(),300)};
$("reset").onclick=async()=>{if(confirm(T("Скинути Wi-Fi, BMS і MQTT до заводських значень?")))msg("sMsg",await api("/api/reset",{}))};

load();setInterval(()=>{if(!document.hidden)status()},3000);
</script></body></html>)HTML";

static const char STATS_HTML[] = R"HTML(<!doctype html>
<html lang="uk"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1,viewport-fit=cover">
<meta name="theme-color" content="#0d1524">
<link rel="icon" href="/icon.svg" type="image/svg+xml" sizes="any"><link rel="icon" href="/favicon.png" type="image/png" sizes="32x32"><link rel="apple-touch-icon" href="/apple-touch-icon.png"><title>Статистика JK BMS</title>
)HTML" CSS_LINK I18N_LINK ZOOM_JS R"HTML(</head>
<body>
<header class="top"><div><div class="dev" id="ttl">Статистика</div><div class="sub" id="sub"></div></div>
<div class="hc"><nav class="tabs"><a href="/">Статус</a><a href="/stats" class="on">Статистика</a><a href="/settings">Налаштування</a></nav><div class="zoom" role="group" aria-label="Масштаб сторінки"><button type="button" id="zm" aria-label="Зменшити">−</button><button type="button" class="zv" id="zv">Екран</button><button type="button" id="zp" aria-label="Збільшити">+</button></div></div></header>
<main class="stats">
<div class="tools">
  <div class="viewsw" id="viewsw" hidden role="group" aria-label="Вигляд">
    <button type="button" data-v="side">Поруч</button><button type="button" data-v="tabs">Окремо</button>
  </div>
</div>
<div class="banner" id="tbanner" hidden></div>
<div class="side" id="side" hidden></div>
<nav class="bats" id="bats" hidden></nav>
<div class="col">
<section class="card sec-today">
  <h2><span>Сьогодні</span><span class="num" id="tDate"></span></h2>
  <p class="now" id="now"><i></i><span id="nowTxt">—</span></p>
  <div class="today num">
    <div><span>Від батареї</span><b id="tDis">—</b></div>
    <div><span>Віддано</span><b id="tOut">—</b></div>
    <div><span>Заряджено</span><b id="tIn">—</b></div>
    <div><span>Періодів розряду</span><b id="tPer">—</b></div>
    <div><span>Найдовший розряд</span><b id="tLng">—</b></div>
    <div><span>Час заряду</span><b id="tChg">—</b></div>
    <div><span>SOC за добу</span><b id="tSoc">—</b></div>
    <div><span>Дані від BMS</span><b id="tCov">—</b></div>
  </div>
</section>
<section class="card sec-ev">
  <h2><span id="evTitle">Переходи сьогодні</span></h2>
  <p class="now" id="chgEnd"><i></i><span id="chgEndTxt">—</span></p>
  <ul class="ev num" id="ev"></ul>
  <p class="empty" id="evEmpty" hidden>За цю добу переходів немає.</p>
</section>
</div>
<section class="card sec-days">
  <h2><span>По днях</span></h2>
  <div class="tblw"><table class="t">
    <thead><tr><th>Дата</th><th>Від бат.</th><th>Віддано</th><th>Заряд</th><th>Розряди</th><th>SOC мін</th></tr></thead>
    <tbody id="days"></tbody></table></div>
  <p class="hint">Час у форматі год:хв, енергія в кВт·год. Натисніть на день, щоб побачити переходи заряд/розряд.</p>
  <div class="btns"><button type="button" id="moreDays" hidden></button><a class="btn" id="csvDays">CSV по днях</a><a class="btn" id="csvEv">CSV переходів</a></div>
</section>
</main>
<script>
i18nDom();
const $=id=>document.getElementById(id);
const esc=s=>String(s).replace(/[&<>"']/g,c=>({"&":"&amp;","<":"&lt;",">":"&gt;",'"':"&quot;","'":"&#39;"}[c]));
const WD=["Нд","Пн","Вт","Ср","Чт","Пт","Сб"].map(x=>T(x));
const ls=(k,v)=>{try{if(v===undefined)return localStorage.getItem(k);localStorage.setItem(k,v)}catch(e){return null}};
// батарея й вигляд («Поруч» / «Окремо») - спільні зі сторінкою Статус
let cur=+ls("bat")||0,view=ls("view")||"side",selDate=0,todayDate=0,timeSent=false,timer=0,seq=0,allDays=false;
{const m=location.hash.match(/^#b(\d)$/);if(m){cur=+m[1]-1;view="tabs"}}
const DAYS_TABS=14,DAYS_SIDE=7;   // скільки днів у таблиці: «Окремо» (решта - кнопкою), «Поруч»
function dur(sec){sec=Math.round(sec||0);const h=Math.floor(sec/3600),m=Math.floor(sec%3600/60);
 return h?T("{0} год {1} хв",h,m):T("{0} хв",m)}
function kwh(wh){return(+wh/1000).toFixed(2)}
function hmm(sec){sec=Math.round(sec||0);return Math.floor(sec/3600)+":"+String(Math.floor(sec%3600/60)).padStart(2,"0")}
function dLabel(d){const y=Math.floor(d/10000),mo=Math.floor(d/100)%100,da=d%100,dt=new Date(y,mo-1,da);
 return `${WD[dt.getDay()]}, ${String(da).padStart(2,"0")}.${String(mo).padStart(2,"0")}`}
function dLabelHtml(d){const l=dLabel(d),k=l.indexOf(", ");return `<span class="wd">${l.slice(0,k+2)}</span>${l.slice(k+2)}`}
function hhmm(ts){const t=new Date(ts*1000);return String(t.getHours()).padStart(2,"0")+":"+String(t.getMinutes()).padStart(2,"0")}
const ST={dis:T("Розряд"),chg:T("Заряд"),idle:T("Спокій")},PREV={dis:T("розряд"),chg:T("заряд"),idle:T("спокій")};
async function getJ(u){const r=await fetch(u,{cache:"no-store"});if(!r.ok)throw new Error(r.status);return r.json()}
const nowHtml=t=>t.state?T("Зараз <b>{0}</b> з {1}",ST[t.state],hhmm(t.since)):T("Стан ще не визначено: чекаю дані від BMS");

// Переходи за добу. cmp - компактний рядок для картки «Поруч» (без напруги й струму, вони в CSV).
// Повертає останній кінець заряду (перехід із заряду в інший стан) і останній стан.
function evFill(ul,list,cmp){ul.innerHTML="";let prev=null,lastEnd=null;
 list.forEach(e=>{const li=document.createElement("li");li.className=e.st;
  const end=!e.carry&&prev==="chg"&&e.st!=="chg";if(end)lastEnd=e;
  const tag=end?'<span class="tag">'+T("кінець заряду")+'</span> ':"",pn=prev?PREV[prev]:T("попередній стан");
  const was=e.init?T("початок обліку"):cmp?pn+" "+dur(e.prev):T("{0} тривав {1}",pn,dur(e.prev));
  const extra=e.carry?T("триває з {0}",new Date(e.ts*1000).toLocaleString(LOCALE,{day:"2-digit",month:"2-digit",hour:"2-digit",minute:"2-digit"}))
   :tag+(cmp?`SOC ${e.soc}%, ${was}`:`SOC ${e.soc}%, ${e.v} V, ${e.i} A, ${was}`);
  li.innerHTML=`<span>${e.carry?"00:00":hhmm(e.ts)}</span><span class="st">${ST[e.st]||"—"}</span><small>${extra}</small>`;
  ul.appendChild(li);prev=e.st});
 return {lastEnd,prev}}
function endFill(p,r){p.className="now"+(r.lastEnd?" chg":"");
 p.lastElementChild.innerHTML=r.lastEnd?T("Заряд завершено о <b>{0}</b>, SOC {1}%, заряд тривав {2}",hhmm(r.lastEnd.ts),r.lastEnd.soc,dur(r.lastEnd.prev))
  :T(r.prev==="chg"?"Заряд триває":"За цю добу заряд не завершувався")}
function dayRow(d,today,cmp,selected,onPick){
 const tr=document.createElement("tr");tr.dataset.d=d.d;if(d.d===selected)tr.className="sel";
 const lbl=today?(cmp?'<span class="lw">'+T("Сьогодні")+'</span><span class="ln">'+T("Сьог.")+'</span>':T("Сьогодні")):dLabelHtml(d.d);
 tr.innerHTML=`<td>${lbl}</td><td>${hmm(d.dis)}</td><td>${kwh(d.out)}</td><td>${kwh(d.in)}</td>`+
  (cmp?"":`<td>${d.per}</td><td>${d.smin!==undefined?d.smin+"%":"—"}</td>`);
 tr.onclick=()=>{tr.parentNode.querySelectorAll("tr").forEach(r=>r.classList.toggle("sel",r===tr));onPick(d.d)};
 return tr}
const todayRow=t=>({d:t.date,dis:t.dis_s,out:t.out_wh,in:t.in_wh,per:t.periods,smin:t.soc_min});

// ---- Перемикач «Поруч / Окремо» ----
function setMode(side,count){const sw=$("viewsw");sw.hidden=count<2;
 sw.querySelectorAll("button").forEach(b=>b.classList.toggle("on",b.dataset.v===(side?"side":"tabs")));
 document.body.classList.toggle("sidemode",side);$("side").hidden=!side}
document.querySelectorAll("#viewsw button").forEach(b=>b.onclick=()=>{if(view===b.dataset.v)return;view=b.dataset.v;ls("view",view);
 history.replaceState(null,"",view==="tabs"?"#b"+(cur+1):location.pathname);load()});
function timeBanner(tm){const bn=$("tbanner");
 if(!tm.valid){bn.hidden=false;bn.textContent=T("Годинник плати ще не синхронізовано, тому статистика поки не збирається. Час підтягнеться з інтернету автоматично.");
  if(!timeSent){timeSent=true;fetch("/api/time",{method:"POST",body:new URLSearchParams({ms:Date.now()})}).then(()=>setTimeout(load,1500))}}
 else bn.hidden=true}

// ---- «Окремо»: одна батарея, вкладки ----
function tabs(list){
 const en=list.map((x,k)=>({...x,k})).filter(x=>x.en),nav=$("bats");
 if(en.length&&!en.some(x=>x.k===cur)){cur=en[0].k;return false}
 nav.hidden=en.length<2;if(nav.hidden)return true;
 nav.innerHTML="";en.forEach(x=>{const e=document.createElement("button");e.type="button";
  e.className="bat"+(x.k===cur?" on":"")+(x.online?" online":"");e.setAttribute("aria-pressed",x.k===cur);
  e.innerHTML=`<i></i><span>${esc(x.name)}</span><b class="num">${x.soc!==undefined?x.soc+"%":"—"}</b>`;
  e.onclick=()=>{if(x.k===cur)return;cur=x.k;ls("bat",cur);history.replaceState(null,"","#b"+(cur+1));selDate=0;load()};
  nav.appendChild(e)});
 return true}
function renderTabs(j){const t=j.today||{};
 if(t.valid){todayDate=t.date;if(!selDate)selDate=t.date;
  $("tDate").textContent=dLabel(t.date);$("now").className="now "+(t.state||"");$("nowTxt").innerHTML=nowHtml(t);
  $("tDis").textContent=dur(t.dis_s);$("tChg").textContent=dur(t.chg_s);
  $("tOut").innerHTML=kwh(t.out_wh)+"<small>"+T("кВт·год")+"</small>";$("tIn").innerHTML=kwh(t.in_wh)+"<small>"+T("кВт·год")+"</small>";
  $("tPer").textContent=t.periods;$("tLng").textContent=t.longest_s?dur(t.longest_s):"—";
  $("tSoc").textContent=t.soc_min!==undefined?`${t.soc_min}–${t.soc_max}%`:"—";$("tCov").textContent=dur(t.cover_min*60)}
 const rows=(t.valid?[todayRow(t)]:[]).concat(j.days||[]),tb=$("days"),n=allDays?rows.length:Math.min(rows.length,DAYS_TABS);
 tb.innerHTML="";rows.slice(0,n).forEach((d,k)=>tb.appendChild(dayRow(d,t.valid&&k===0,false,selDate,v=>{selDate=v;events()})));
 const mb=$("moreDays");mb.hidden=rows.length<=DAYS_TABS;mb.textContent=allDays?T("Згорнути"):T("Показати всі дні ({0})",rows.length);
 $("csvDays").href=`/api/stats.csv?b=${cur}&type=days`;$("csvEv").href=`/api/stats.csv?b=${cur}&type=events`;
 if(selDate)events()}
$("moreDays").onclick=()=>{allDays=!allDays;load()};
async function events(){const date=selDate,b=cur;if(!date)return;
 $("evTitle").textContent=date===todayDate?T("Переходи сьогодні"):T("Переходи, {0}",dLabel(date));
 let j;try{j=await getJ(`/api/events?b=${b}&date=${date}`)}catch(e){return}
 if(date!==selDate||b!==cur)return;
 const list=j.events||[];endFill($("chgEnd"),evFill($("ev"),list,false));$("evEmpty").hidden=list.length>0}

// ---- «Поруч»: картка на кожну батарею ----
const cards={},sel={};
function card(k){if(cards[k])return cards[k];
 const c=document.createElement("section");c.className="card scard";
 c.innerHTML=`<button type="button" class="bh" title="Відкрити детально"><i></i><b></b><span class="bsoc num"></span></button>
 <p class="now" data-f="now"><i></i><span>—</span></p>
 <div class="mkv num">
  <div><span>Від батареї</span><b data-f="dis">—</b></div><div><span>Віддано</span><b data-f="out">—</b></div>
  <div><span>Заряджено</span><b data-f="in">—</b></div><div><span>Час заряду</span><b data-f="chg">—</b></div>
  <div><span>Розрядів</span><b data-f="per">—</b></div><div><span>Найдовший</span><b data-f="lng">—</b></div>
  <div><span>SOC за добу</span><b data-f="soc">—</b></div><div><span>Дані від BMS</span><b data-f="cov">—</b></div>
 </div>
 <div class="sgrid"><div>
  <h3 class="sh"><span data-f="evt">Переходи сьогодні</span></h3>
  <p class="now" data-f="end"><i></i><span>—</span></p>
  <ul class="ev cmp num" data-f="ev"></ul>
  <p class="empty" data-f="evE" hidden>За цю добу переходів немає.</p>
 </div><div>
  <h3 class="sh"><span>Останні дні</span><small>год:хв, кВт·год</small></h3>
  <table class="t cmp"><thead><tr><th>Дата</th><th>Від бат.</th><th data-i18n="thOut">Віддано</th><th data-i18n="thIn">Заряд</th></tr></thead><tbody data-f="days"></tbody></table>
 </div></div>`;
 i18nDom(c);
 const f={};c.querySelectorAll("[data-f]").forEach(e=>f[e.dataset.f]=e);
 c.querySelector(".bh").onclick=()=>{view="tabs";ls("view",view);cur=k;ls("bat",k);selDate=sel[k]||0;history.replaceState(null,"","#b"+(k+1));load()};
 return cards[k]={c,f,today:0}}
function renderSide(all){const box=$("side");box.style.setProperty("--n",all.length);box.className="side n"+all.length;
 const keep=new Set(all.map(j=>j.b));Object.keys(cards).forEach(k=>{if(!keep.has(+k)){cards[k].c.remove();delete cards[k]}});
 all.forEach((j,i)=>{const k=j.b,o=card(k),f=o.f,t=j.today||{},x=(j.list||[])[k]||{};
  if(box.children[i]!==o.c)box.insertBefore(o.c,box.children[i]||null);
  const h=o.c.querySelector(".bh");h.classList.toggle("on",!!x.online);h.querySelector("b").textContent=x.name||T("Батарея {0}",k+1);
  h.querySelector(".bsoc").textContent=x.soc!==undefined?x.soc+"%":"";
  if(t.valid){o.today=t.date;if(!sel[k])sel[k]=t.date;
   f.now.className="now "+(t.state||"");f.now.lastElementChild.innerHTML=nowHtml(t);
   f.dis.textContent=dur(t.dis_s);f.chg.textContent=dur(t.chg_s);
   f.out.innerHTML=kwh(t.out_wh)+"<small> "+T("кВт·год")+"</small>";f.in.innerHTML=kwh(t.in_wh)+"<small> "+T("кВт·год")+"</small>";
   f.per.textContent=t.periods;f.lng.textContent=t.longest_s?dur(t.longest_s):"—";
   f.soc.textContent=t.soc_min!==undefined?`${t.soc_min}–${t.soc_max}%`:"—";f.cov.textContent=dur(t.cover_min*60)}
  const rows=(t.valid?[todayRow(t)]:[]).concat(j.days||[]).slice(0,DAYS_SIDE);f.days.innerHTML="";
  rows.forEach((d,n)=>f.days.appendChild(dayRow(d,t.valid&&n===0,true,sel[k],v=>{sel[k]=v;sideEvents(k)})));
  sideEvents(k)})}
async function sideEvents(k){const o=cards[k],date=sel[k];if(!o||!date)return;
 o.f.evt.textContent=date===o.today?T("Переходи сьогодні"):T("Переходи, {0}",dLabel(date));
 let j;try{j=await getJ(`/api/events?b=${k}&date=${date}`)}catch(e){return}
 if(date!==sel[k]||!cards[k])return;
 const list=j.events||[];endFill(o.f.end,evFill(o.f.ev,list,true));o.f.evE.hidden=list.length>0}

async function load(){clearTimeout(timer);const my=++seq;
 try{
  const j=await getJ(`/api/stats?b=${cur}&days=31`);if(my!==seq)return;
  const list=j.list||[],en=list.map((x,k)=>({...x,k})).filter(x=>x.en),tm=j.time||{};
  timeBanner(tm);const tt=tm.valid?T("час плати {0}",tm.local):T("час не синхронізовано");
  const side=view==="side"&&en.length>1;setMode(side,en.length);
  if(side){
   const all=await Promise.all(en.map(x=>x.k===cur?j:getJ(`/api/stats?b=${x.k}&days=${DAYS_SIDE}`)));if(my!==seq)return;
   all.forEach((r,i)=>{r.b=en[i].k;r.list=list});renderSide(all);$("sub").textContent=tt;
  }else{
   if(!tabs(list)){load();return}
   renderTabs(j);const name=(list[cur]&&list[cur].name)||"";$("sub").textContent=(!$("bats").hidden&&name?name+", ":"")+tt}
  window.fitReady&&fitReady();  // «Вмістити в екран»: міряти висоту після першої відповіді плати
 }catch(e){if(my!==seq)return}
 if(my===seq&&!document.hidden)timer=setTimeout(load,10000)}
zoomBar();
document.addEventListener("visibilitychange",()=>{if(!document.hidden)load()});
load();
</script></body></html>)HTML";
