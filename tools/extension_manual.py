# SPDX-License-Identifier: GPL-3.0-or-later
"""Build one local, self-contained manual from the two public configuration guides."""
from argparse import ArgumentParser
from html import escape
from pathlib import Path
import re


def chapters(data, pattern):
    matches = list(re.finditer(pattern, data, re.M))
    for i, match in enumerate(matches):
        end = matches[i + 1].start() if i + 1 < len(matches) else len(data)
        yield match.group(1), data[match.end():end].strip()


def inline(text):
    text = re.sub(r'!?\[([^\]]+)\]\([^)]+\)', r'\1', text)
    text = re.sub(r'\*\*(.+?)\*\*', r'<strong>\1</strong>', escape(text))
    return re.sub(r'`([^`]+)`', r'<code>\1</code>', text)


def render(body):
    # The input guides use INI fences, MyST notes, heading levels and tables.
    result = []
    raw = []
    fence = None
    table = False
    for line in [*body.splitlines(), '']:
        s = line.strip()
        if fence is not None:
            if s != '```':
                raw.append(line)
                continue
            if fence == '{note}':
                result.append('<aside>' + render('\n'.join(raw)) + '</aside>')
            else:
                result.append('<pre><code>' + escape('\n'.join(raw)) + '</code></pre>')
            raw, fence = [], None
            continue
        cells = s.startswith('|') and s.count('|') > 1
        if not cells and table:
            result.append('</table></div>')
            table = False
        if not s or s.startswith('[↑') or s in ('---', '***'):
            continue
        if s.startswith('```'):
            fence = s[3:].strip()
        elif cells:
            if re.fullmatch(r'[-:| \t]+', s):
                continue
            tag = 'td' if table else 'th'
            if not table:
                result.append('<div class="grid"><table>')
            result.append('<tr>' + ''.join(f'<{tag}>{inline(c.strip())}</{tag}>'
                          for c in s.strip('|').split('|')) + '</tr>')
            table = True
        elif s.startswith('#'):
            result.append('<h4>' + inline(s.lstrip('# ')) + '</h4>')
        elif s.startswith('>'):
            result.append('<aside>' + inline(s.lstrip('> ')) + '</aside>')
        elif re.fullmatch(r'\[.+\]\(#[^)]*\)', s):
            continue
        else:
            result.append('<p>' + inline('• ' + s[2:] if s.startswith('- ') else s) + '</p>')
    if fence is not None:
        raise ValueError('Unclosed block in ' + body[:80])
    return '\n'.join(result)


def topic(title):
    for idx, pattern in [
        (9, '附加效果'), (12, '地图|脚本|计时器|小队|所属方|AI |超时空|掉箱|单位箱'),
        (3, '配置和验证|图标提示|换肤|选中信息'), (4, '部署|乘客|路径点|接近目标|散开'),
        (5, '建筑生产|建造限制|建筑邻接|让路'), (6, '供电|电厂|发电|基地中心|墙体'),
        (7, '类型规则|工程师|飞机租借|免费 MCV')]:
        if re.search(pattern, title):
            return idx
    return 8


def player_prose(text):
    """Use the package introduction as the sole version reference."""
    # The source chapters describe separate milestones. Only remove old
    # build notes from prose. A numeric literal inside an INI example may be
    # a real game value even when it looks like a version identifier.
    parts = re.split(r'(^~~~[^\n]*\n.*?^~~~[ \t]*$|^```[^\n]*\n.*?^```[ \t]*$)', text, flags=re.M | re.S)
    for i in range(0, len(parts), 2):
        prose = re.sub(
            r'(?:本批配套引擎的存档格式|配套引擎存档格式|当前策略块格式|x64 存档格式|当前存档版本'
            r'|(?:配套)?引擎存档版本升至|存档版本 \d+，旧存档|地图规则版本(?:仍)?为 \d+)'
            r'[^。\n]*。', '', parts[i])
        prose = re.sub(r'应使用协议 0x[0-9a-fA-F]+，相同规则能力', '应使用本包的协议、相同规则能力', prose)
        prose = re.sub(r'，地图规则版本 \d+ 或 \d+，存档版本见文首', '，存档版本见文首', prose)
        parts[i] = prose
    return ''.join(parts)


def sections(ka, ph, intro, native_ka=None):
    names = ['入门与联机']
    groups = [[('共用', title, text) for title, text in chapters(intro, r'^## (.+)$')]]
    for title, body in chapters(ka[ka.index('## 一、日志'):], r'^## (.+)$'):
        name = title.split('、', 1)[-1]
        if name.startswith('KO '):
            name = '统一 AE 与低血触发'
        if name.startswith('通用计数'):
            name = '通用计数器'
        names.append(name)
        parts = list(chapters(body, r'^### (.+)$'))
        if not parts:
            raise ValueError(title)
        preface = body.partition('### ')[0].strip()
        groups.append([('万花镜', h, (preface + '\n\n' if not i else '') + desc)
                       for i, (h, desc) in enumerate(parts)])
    if len(groups) != 15:
        raise ValueError('Review grouping after a chapter change')
    config = ph[ph.index('## P03 配置和验证'):ph.index('## 来源')]
    for title, text in chapters(config, r'^#{2,3} (.+)$'):
        name = re.sub(r'^[PN]\d+ ', '', title)
        if name == '配置和验证':
            name = '切页、选中面板和超级武器侧栏'
        idx = 3 if title.startswith('P03 ') else topic(title)
        if idx == 9:
            name = '统一 AE 的属性、叠加与限制'
        groups[idx].append(('Phobos', name, player_prose(text)))
    if native_ka:
        # Keep port-specific qualifications next to the relevant examples.
        # The original, cross-version guide is useful but does not guarantee
        # that an option works in the native engine.
        config = native_ka.split('## 已接入的配置', 1)[1].split('### 本地联调', 1)[0]
        config = config[config.index('玩家配置 ra2md.ini'):]
        config = re.sub(r'存档布局已更新至 `0x[0-9A-Fa-f]+`，请开新局。', '请使用本包开新局。', config)
        entries = [('万花镜 x64', '操作与界面设置', config.partition('### ')[0].strip())]
        entries.extend(('万花镜 x64', h, desc) for h, desc in chapters(config, r'^### (.+)$'))
        names.insert(1, '万花镜 x64 接入说明')
        groups.insert(1, entries)
    return zip(names, groups)


def build(ka, ph, intro, native_ka=None):
    links, pages = [], []
    count = 0
    for i, (name, parts) in enumerate(sections(ka, ph, intro, native_ka)):
        sub, cards = [], []
        for j, (source, title, body) in enumerate(parts):
            title = escape(title)
            uid = f't{i}-{j}'
            flag = {'共用': 'AE', '万花镜': 'K', '万花镜 x64': 'K64', 'Phobos': 'P'}[source]
            label = '万花镜通用' if native_ka and source == '万花镜' else source
            sub.append(f'<a href="#{uid}"><b>{flag}</b>{title}</a>')
            cards.append(f'<article id="{uid}" data-by="{source}"><small>{label}</small>'
                         f'<h3>{title}</h3>{render(body)}</article>')
            count += 1
        name = escape(name)
        links.append(f'<details{" open" if i == 0 else ""}><summary>{name}</summary>'
                     + ''.join(sub) + '</details>')
        pages.append(f'<section><h2>{i:02d}　{name}</h2>' + ''.join(cards) + '</section>')
    page = PAGE
    if native_ka:
        page = page.replace('<option>万花镜</option>', '<option>万花镜 x64</option>'
                            '<option value="万花镜">万花镜通用</option>')
        page = page.replace('</header>', '<aside>查万花镜功能时优先查看「万花镜 x64」条目。'
                            '「万花镜通用」保留跨版本说明，部分功能仅适用于旧平台。</aside></header>')
    return (page.replace('@@links', ''.join(links)).replace('@@count', str(count))
            .replace('@@pages', '\n'.join(pages)))


PAGE = r"""<!doctype html><html lang="zh-CN"><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>万花镜 × Phobos · x64 配置手册</title>
<style>
*{box-sizing:border-box}body{margin:0;color:#192e3b;background:#f4f6f4;font:16px/1.78 system-ui,"Microsoft YaHei",sans-serif}
main{max-width:1340px;display:grid;grid-template-columns:300px minmax(0,1fr);margin:auto}
nav{background:#122c36;padding:26px 18px;position:sticky;top:0;height:100vh;overflow:auto;color:#fff}
h1{font-size:21px;margin:0 0 14px}input,select{font:inherit;max-width:100%;border:0;border-radius:5px;padding:6px 9px}
input{width:100%;margin-bottom:10px}select{font-size:14px}output{font-size:13px;color:#bfe9dd;margin-left:12px}
details{border-top:1px solid #32525b;margin-top:10px;padding-top:10px}summary{cursor:pointer;font-size:15px}
a{display:block;padding:5px 0 5px 10px;text-decoration:none;color:#c8dcdf;font-size:14px}a:hover,summary:hover{color:#ffdf93}
b{font:12px monospace;display:inline-block;width:28px;color:#80ddcf}header{padding:38px 0 8px}
header strong{font-size:clamp(24px,3vw,37px);letter-spacing:-.04em}header p{color:#47646f;margin:6px 0}
#content{min-width:0;padding:0 clamp(12px,4vw,48px) 90px}h2{font-size:21px;margin:30px 0 12px;color:#086457}
article{margin:0 0 18px;padding:clamp(14px,3vw,30px);background:white;border:1px solid #dae4e3;border-radius:10px;scroll-margin-top:14px;overflow-wrap:anywhere}
article:target{border-color:#07806e}small{float:right;background:#def4ec;color:#16584c;padding:2px 10px;border-radius:5px}
[data-by=Phobos] small{color:#305594;background:#eaf0ff}h3{margin:0 0 18px;font-size:21px}h4{font-size:18px;margin:24px 0 7px}
p{margin:8px 0}aside{padding:8px 14px;border-left:3px solid #d6a342;background:#fff9e9;font-size:14px;margin:10px 0}
code{font:14px/1.8 Consolas,monospace;background:#edf4f2;padding:1px 4px;border-radius:3px}
pre{padding:15px 20px;background:#142f3a;color:#d6f6ee;border-radius:7px;overflow:auto;tab-size:4}
pre code{background:none;font-size:15px;padding:0}.grid{overflow:auto}table{border-collapse:collapse;width:100%;font-size:14px}
td,th{padding:8px 12px;text-align:left;border:1px solid #dbe6e3;min-width:97px}th{background:#eef6f3}
[hidden]{display:none!important}@media(max-width:820px){main{display:block}nav{position:static;height:auto;max-height:40vh;padding:15px}
article{scroll-margin-top:8px}header{padding-top:15px}}@media print{main{display:block}nav{display:none}pre{white-space:pre-wrap;color:black;background:white}}
</style><main><nav><h1>万花镜 × Phobos</h1>
<input type="search" id="q" aria-label="搜索配置" placeholder="搜索标签、节名或中文功能">
<select id="by" aria-label="筛选来源"><option value="">全部来源</option><option>共用</option><option>万花镜</option><option>Phobos</option></select>
<output id="total" aria-live="polite">@@count 个条目</output>@@links</nav>
<div id="content"><header><strong>原生 x64 配置手册</strong><p>按功能查找两个扩展的配置。多个关键词用空格分隔，按 Esc 清空搜索。</p></header>
<p id="none" hidden>未找到对应配置。尝试去掉等号、清空来源筛选或改用英文标签。</p>@@pages</div></main>
<script>
const q=document.querySelector('#q'),by=document.querySelector('#by'),total=document.querySelector('#total');
const groups=Array.from(document.querySelectorAll('nav details'),(menu,i)=>{
 const area=document.querySelectorAll('section')[i];
 const items=Array.from(menu.querySelectorAll('a'),link=>{
  const page=document.getElementById(link.hash.slice(1));
  const fields=Array.from(page.children,element=>element.textContent);
  return {link,page,text:[area.querySelector('h2').textContent,...fields].join(' ').toLowerCase()};
 });
 return {menu,area,items};
});
function filter(){
 const words=q.value.trim().toLowerCase().split(/\s+/).filter(Boolean);
 let n=0;
 groups.forEach(({menu,area,items},i)=>{
  let hit=0;
  items.forEach(({link,page,text})=>{
   const ok=(!by.value||page.dataset.by===by.value)&&words.every(s=>text.includes(s));
   page.hidden=link.hidden=!ok;
   if(ok)hit++;
  });
  menu.hidden=area.hidden=!hit;menu.open=!!words.length||!!by.value||i===0;n+=hit;
 });
 total.textContent=n+' 个条目';document.getElementById('none').hidden=n>0;
 window.scrollTo(0,0);
}
q.oninput=by.onchange=filter;
document.addEventListener('keydown',e=>{if(e.key==='Escape'){q.value=by.value='';filter();q.focus()}});
</script></html>"""


if __name__ == '__main__':
    cli = ArgumentParser(description=__doc__)
    cli.add_argument('kaleidoscope', type=Path)
    cli.add_argument('phobos', type=Path)
    cli.add_argument('output', type=Path)
    cli.add_argument('--native-kaleidoscope', type=Path, help='Native x64 configuration README')
    args = cli.parse_args()
    root = Path(__file__).resolve().parents[1]
    files = [args.kaleidoscope, args.phobos, root / 'modern/EXTENSION-CONFIG.md']
    if args.native_kaleidoscope:
        files.append(args.native_kaleidoscope)
    page = build(*(f.read_text(encoding='utf-8-sig') for f in files))
    with args.output.open('x', encoding='utf-8', newline='\n') as dest:
        dest.write(page)
    print(args.output.name, page.count('<article '), 'entries,', page.count('<pre>'), 'examples')
