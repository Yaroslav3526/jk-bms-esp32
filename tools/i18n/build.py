#!/usr/bin/env python3
"""Переклад вебінтерфейсу англійською (Ukrainian -> English web UI translation).

Тексти сторінок у src/web_ui.h - українською. Цей скрипт:
  1. збирає з web_ui.h усі тексти, що показуються користувачу (аргументи T(), масиви тривог і
     параметрів, статичний HTML і атрибути title/placeholder/aria-label);
  2. перевіряє, що для кожного є переклад у tools/i18n/en.py (інакше - помилка зі списком);
  3. генерує src/web_i18n.h (словник + функції T() / i18nDom(), віддається як /i18n.js).

Запуск з кореня проєкту:  python3 tools/i18n/build.py
"""
import json, os, re, sys
HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(HERE))
sys.path.insert(0, HERE)
from en import EN, EN_HTML

src = open(os.path.join(ROOT, "src", "web_ui.h"), encoding="utf-8").read()
cyr = re.compile("[\u0400-\u04FF]")
norm = lambda x: re.sub(r"\s+", " ", x.replace("&nbsp;", " ")).strip()
keys = {}

def add(k,where):
    k=norm(k)
    if k and cyr.search(k): keys.setdefault(k,where)
# 1) аргументи T( / t( - усі рядкові літерали першого аргументу (включно з тернарними)
for m in re.finditer(r'(?<![A-Za-z_.])[Tt]\(',src):
    i=m.end();depth=1;j=i;q=None;args=[];cur=''
    while j<len(src) and depth:
        c=src[j]
        if q:
            if c=='\\': j+=2;continue
            if c==q: q=None
        elif c in '"\'`': q=c
        elif c=='(': depth+=1
        elif c==')': depth-=1
        elif c==',' and depth==1: break
        j+=1
    first=src[i:j]
    for lit in re.findall(r'"((?:[^"\\]|\\.)*)"|\'((?:[^\'\\]|\\.)*)\'',first):
        add((lit[0] or lit[1]).replace("\\'","'"),'T')
# 2) масиви, що йдуть через T(): ERR, ERR_UART, KV (перший елемент), WD
for name in ('ERR','ERR_UART','WD'):
    m=re.search(r'const '+name+r'=\[(.*?)\]',src,re.S)
    for lit in re.findall(r'"([^"]*)"',m.group(1)): add(lit,name)
m=re.search(r'const KV=\[(.*?)\]\];',src,re.S)
for lit in re.findall(r'\["([^"]+)"',m.group(1)): add(lit,'KV')
# 3) статичні тексти й атрибути в HTML сторінок і в HTML-шаблонах скриптів
pages=re.findall(r'R"HTML\((.*?)\)HTML"',src,re.S)
html='\n'.join(pages)
html=re.sub(r'<script>.*?</script>',lambda m:' '.join(re.findall(r'`([^`]*)`',m.group(0),re.S))+' '+' '.join(re.findall(r"'(<[^']*)'",m.group(0))),html,flags=re.S)
html=re.sub(r'<p class="hint" data-i18n="\w+">.*?</p>','',html,flags=re.S)   # абзаци з розміткою - у EN_HTML
for t in re.findall(r'>([^<>]+)<',html):
    if '${' in t: t=re.sub(r'\$\{[^}]*\}','',t)
    add(t,'html')
for a in re.findall(r'(?:title|placeholder|aria-label)="([^"]+)"',html): add(a,'attr')
for t in re.findall(r'<title>([^<]+)</title>',html): add(t,'title')

# службові уламки шаблонів (вираз JS після закритих лапок) - не тексти
keys = {k: w for k, w in keys.items() if not re.search(r'",|Math\.|\bT\(|\)\}$', k)}
en = {norm(k): v for k, v in EN.items()}
missing = [k for k in keys if k not in en]
unused = [k for k in en if k not in keys]
if unused:
    print("not used anymore (can be removed from en.py):", *unused, sep="\n  ")
if missing:
    print("MISSING translations in tools/i18n/en.py:", *missing, sep="\n  ")
    sys.exit(1)

js='''(function(){
var L=window.LANG==="en"?"en":"uk";
// Ключ - український текст сторінки (пробіли нормалізовано), значення - англійський.
var EN='''+json.dumps(en,ensure_ascii=False,separators=(',',':'),sort_keys=True)+''';
// Абзаци з розміткою всередині: елемент data-i18n="ключ" отримує цей HTML цілком.
var EN_HTML='''+json.dumps(EN_HTML,ensure_ascii=False,separators=(',',':'))+''';
function norm(s){return s.replace(/\\s+/g," ").trim()}
function tr(s){var m=/^(\\s*)([\\s\\S]*?)(\\s*)$/.exec(s),v=EN[norm(m[2])];return v===undefined?null:m[1]+v+m[3]}
// T("текст {0} і {1}", a, b): переклад (якщо мова англійська) і підстановка параметрів
window.T=function(s){var a=arguments,r=L==="en"&&s!=null?tr(String(s)):null;r=r===null?String(s):r;
 return a.length>1?r.replace(/\\{(\\d)\\}/g,function(x,n){n=+n+1;return n<a.length?a[n]:x}):r};
// Статичні тексти й атрибути title / placeholder / aria-label всередині root (типово - уся сторінка)
window.i18nDom=function(root){if(L!=="en")return;var whole=!root;root=root||document.body;
 root.querySelectorAll("[data-i18n]").forEach(function(e){var h=EN_HTML[e.getAttribute("data-i18n")];if(h!==undefined)e.innerHTML=h});
 var w=document.createTreeWalker(root,NodeFilter.SHOW_TEXT,null),n,list=[];while((n=w.nextNode()))list.push(n);
 list.forEach(function(t){var p=t.parentNode&&t.parentNode.nodeName;if(p==="SCRIPT"||p==="STYLE")return;var v=tr(t.nodeValue);if(v!==null)t.nodeValue=v});
 [root].concat([].slice.call(root.querySelectorAll("[title],[placeholder],[aria-label]"))).forEach(function(e){
  ["title","placeholder","aria-label"].forEach(function(a){if(e.hasAttribute&&e.hasAttribute(a)){var v=tr(e.getAttribute(a));if(v!==null)e.setAttribute(a,v)}})});
 if(whole){document.documentElement.lang="en";var tt=tr(document.title);if(tt!==null)document.title=tt}};
window.LOCALE=L==="en"?"en-GB":"uk-UA";
})();'''
assert ')JS"' not in js
open(os.path.join(ROOT, 'src', 'web_i18n.h'), 'w', encoding='utf-8').write('''#pragma once
// Переклад вебсторінок англійською. Тексти сторінок у web_ui.h - українською; цей файл містить
// словник «український текст -> англійський» і функції T() (рядки в скриптах) та i18nDom() (статичний
// HTML). Мову задає /lang.js за налаштуванням плати. Віддається як /i18n.js і кешується браузером.
// Згенеровано: python3 tools/i18n/build.py з tools/i18n/en.py - правте переклади там.
static const char I18N_JS[] = R"JS('''+js+''')JS";
''')
print('src/web_i18n.h:', len(js), 'bytes,', len(en), 'entries,', len(keys), 'texts on pages - all translated')
