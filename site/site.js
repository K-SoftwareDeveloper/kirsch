// kirsch サイト共通のスクリプト: ロゴの SVG、テーマ切り替え、コードの色付け、コピー、目次
{
  // テーマ: 保存されていれば使う（なければ OS の設定に任せる）
  const root = document.documentElement;
  try {
    const saved = localStorage.getItem('kirsch-theme');
    if (saved === 'light' || saved === 'dark') root.dataset.theme = saved;
  } catch (e) { /* 保存できない環境では何もしない */ }

  const petal = 'M0 0 C-5 -4 -11 -10 -10 -17 C-9.5 -20 -6 -22 -3 -20 L0 -17 L3 -20 C6 -22 9.5 -20 10 -17 C11 -10 5 -4 0 0 Z';
  const petals = [0, 72, 144, 216, 288].map(a => `<path d="${petal}" fill="url(#kBloom)" transform="rotate(${a})"/>`).join('');
  const stamens = [0, 72, 144, 216, 288].map(a => `<path d="M0 -3 L0 -9" transform="rotate(${a})"/>`).join('');
  const sprite = `<svg width="0" height="0" style="position:absolute" aria-hidden="true" focusable="false"><defs>
<radialGradient id="kCherry" cx=".35" cy=".3" r=".85"><stop offset="0" stop-color="#E50943"/><stop offset=".55" stop-color="#C20638"/><stop offset="1" stop-color="#8F002C"/></radialGradient>
<radialGradient id="kShine" cx=".5" cy=".5" r=".5"><stop offset="0" stop-color="#FF6B91" stop-opacity=".85"/><stop offset="1" stop-color="#FF6B91" stop-opacity="0"/></radialGradient>
<linearGradient id="kBloom" x1="0" y1="0" x2="0" y2="1"><stop offset="0" stop-color="#FFE3EB"/><stop offset=".55" stop-color="#FFA9C0"/><stop offset="1" stop-color="#E50943"/></linearGradient>
<linearGradient id="kLeaf" x1="0" y1="0" x2="1" y2=".4"><stop offset="0" stop-color="#8F002C"/><stop offset="1" stop-color="#E50943"/></linearGradient></defs>
<symbol id="kirsch" viewBox="0 0 200 200">
<path d="M128 116 C126 86 118 58 104 36" fill="none" stroke="#C20638" stroke-width="3.2" stroke-linecap="round"/>
<path d="M64 102 C70 72 84 52 104 36" fill="none" stroke="#E50943" stroke-width="3.2" stroke-linecap="round"/>
<path d="M104 36 C128 12 164 14 188 30 C164 54 128 58 104 36 Z" fill="url(#kLeaf)"/>
<path d="M108 37 C132 30 158 28 180 30" fill="none" stroke="#FF6B91" stroke-opacity=".45" stroke-width="1.2" stroke-linecap="round"/>
<circle cx="128" cy="150" r="36" fill="url(#kCherry)"/>
<ellipse cx="116" cy="136" rx="9" ry="6" transform="rotate(-35 116 136)" fill="url(#kShine)"/>
<circle cx="62" cy="138" r="38" fill="url(#kCherry)" stroke="#0B0006" stroke-opacity=".55" stroke-width="2"/>
<ellipse cx="48" cy="122" rx="10" ry="6.5" transform="rotate(-35 48 122)" fill="url(#kShine)"/>
<g transform="translate(58 62) scale(1.15)" stroke="#0B0006" stroke-width=".7" stroke-opacity=".6">${petals}
<g stroke="#E50943" stroke-width=".5" stroke-linecap="round" fill="none">${stamens}</g>
<circle r="2.6" fill="#C20638" stroke="none"/><circle r="1" fill="#FFE3EB" stroke="none"/></g>
</symbol>
<symbol id="kPetalS" viewBox="-12 -22 24 24"><path d="${petal}" fill="url(#kBloom)"/></symbol></svg>`;
  document.body.insertAdjacentHTML('afterbegin', sprite);

  // 表示する文（ページの言語で選ぶ。英語のページが既定、日本語は ja/ の下）
  const ja = root.lang === 'ja';
  const text = ja
    ? { dark: 'ダークモードに切り替える', light: 'ライトモードに切り替える', copy: 'コピー', copied: 'コピーしました', failed: 'コピーできませんでした' }
    : { dark: 'Switch to dark mode', light: 'Switch to light mode', copy: 'Copy', copied: 'Copied', failed: 'Could not copy' };

  // テーマ切り替えボタン
  const btn = document.querySelector('.theme-btn');
  const isLight = () => root.dataset.theme ? root.dataset.theme === 'light' : matchMedia('(prefers-color-scheme: light)').matches;
  const label = () => { if (btn) btn.setAttribute('aria-label', isLight() ? text.dark : text.light); };
  if (btn) {
    label();
    btn.addEventListener('click', () => {
      root.dataset.theme = isLight() ? 'dark' : 'light';
      try { localStorage.setItem('kirsch-theme', root.dataset.theme); } catch (e) { /* 無視 */ }
      label();
    });
  }

  // コードの色付け（kirsch と shell）
  const esc = s => s.replace(/&/g, '&amp;').replace(/</g, '&lt;').replace(/>/g, '&gt;');
  const kw = new Set('auto break case class const continue default defer else enum escaping extern false fn for if import in interface match module null override panic private protected public ref return self shared static struct super this true unique unsafe virtual weak while operator'.split(' '));
  const ty = new Set('int uint i8 i16 i32 i64 u8 u16 u32 u64 isize usize f32 f64 float double bool char string void List Map Set Result Ok Err'.split(' '));
  const ksRe = /(\/\/[^\n]*|\/\*[\s\S]*?\*\/)|("""[\s\S]*?"""|r?"(?:\\.|[^"\\\n])*"|'(?:\\.|[^'\\])')|(\b\d[\d_]*(?:\.\d+)?(?:[eE][-+]?\d+)?(?:[iuf]\d+)?\b|\b0[xb][0-9A-Fa-f_]+\b)|([A-Za-z_]\w*)/g;
  const paint = (cls, s) => `<span class="t-${cls}">${esc(s)}</span>`;
  const highlightKs = src => {
    let out = '', last = 0;
    for (const m of src.matchAll(ksRe)) {
      out += esc(src.slice(last, m.index));
      const [t, com, str, num, word] = m;
      if (com) out += paint('com', t);
      else if (str) out += paint('str', t);
      else if (num) out += paint('num', t);
      else if (kw.has(word)) out += paint('kw', t);
      else if (ty.has(word) || /^[A-Z]/.test(word)) out += paint('ty', t);
      else out += esc(t);
      last = m.index + t.length;
    }
    return out + esc(src.slice(last));
  };
  const highlightSh = src => src.split('\n').map(line => {
    const i = line.search(/(^|\s)#/);
    if (i < 0) return esc(line);
    return esc(line.slice(0, i)) + paint('com', line.slice(i));
  }).join('\n');
  const highlightToml = src => src.split('\n').map(line => {
    if (/^\s*\[/.test(line)) return paint('kw', line);
    return esc(line).replace(/(&quot;|")([^"]*)"/g, (_, q, s) => `<span class="t-str">"${s}"</span>`);
  }).join('\n');
  for (const el of document.querySelectorAll('pre > code')) {
    const src = el.textContent;
    if (el.classList.contains('ks')) el.innerHTML = highlightKs(src);
    else if (el.classList.contains('sh')) el.innerHTML = highlightSh(src);
    else if (el.classList.contains('toml')) el.innerHTML = highlightToml(src);
  }

  // コピーするボタン
  for (const pre of document.querySelectorAll('pre')) {
    const code = pre.querySelector('code');
    if (!code) continue;
    const b = document.createElement('button');
    b.type = 'button';
    b.className = 'copy';
    b.textContent = text.copy;
    b.addEventListener('click', async () => {
      try {
        await navigator.clipboard.writeText(code.textContent);
        b.textContent = text.copied;
      } catch (e) {
        b.textContent = text.failed;
      }
      setTimeout(() => { b.textContent = text.copy; }, 1600);
    });
    pre.appendChild(b);
  }

  // 狭い画面では目次を閉じておく
  if (matchMedia('(max-width: 1023px)').matches) {
    for (const d of document.querySelectorAll('.toc details')) d.open = false;
  }

  // 目次: いま読んでいる節に印を付ける
  const links = [...document.querySelectorAll('.toc a[href^="#"]')];
  if (links.length && 'IntersectionObserver' in window) {
    const byId = new Map(links.map(a => [a.getAttribute('href').slice(1), a]));
    const tocObserver = new IntersectionObserver(entries => {
      for (const e of entries) {
        if (!e.isIntersecting) continue;
        links.forEach(a => a.classList.remove('on'));
        const a = byId.get(e.target.id);
        if (a) a.classList.add('on');
      }
    }, { rootMargin: '0px 0px -70% 0px' });
    for (const id of byId.keys()) {
      const sec = document.getElementById(id);
      if (sec) tocObserver.observe(sec);
    }
  }

  // ここから下は動き。「視差効果を減らす」設定のときは、どれも動かさない
  const still = matchMedia('(prefers-reduced-motion: reduce)').matches;

  // 読んだ量を示す上の線、スクロールしたらヘッダーに影、ヒーローの奥行き（パララックス）
  const bar = document.createElement('div');
  bar.className = 'progress';
  bar.setAttribute('aria-hidden', 'true');
  document.body.prepend(bar);
  const head = document.querySelector('.site-head');
  const stage = document.querySelector('.stage');
  let ticking = false;
  const onScroll = () => {
    ticking = false;
    const y = window.scrollY;
    const max = document.documentElement.scrollHeight - window.innerHeight;
    bar.style.setProperty('--progress', max > 0 ? Math.min(1, y / max).toFixed(4) : '0');
    if (head) head.classList.toggle('scrolled', y > 8);
    if (stage && !still) stage.style.setProperty('--sy', (Math.min(y, 1200) * 0.3).toFixed(1));
  };
  window.addEventListener('scroll', () => {
    if (!ticking) { ticking = true; requestAnimationFrame(onScroll); }
  }, { passive: true });
  onScroll();

  // ヒーローの層は、マウスの位置にも少しだけついてくる
  if (stage && !still && matchMedia('(pointer: fine)').matches) {
    const area = stage.closest('.hero') || stage;
    area.addEventListener('pointermove', e => {
      const r = stage.getBoundingClientRect();
      stage.style.setProperty('--mx', ((e.clientX - r.left) / r.width - 0.5).toFixed(3));
      stage.style.setProperty('--my', ((e.clientY - r.top) / r.height - 0.5).toFixed(3));
    });
    area.addEventListener('pointerleave', () => {
      stage.style.setProperty('--mx', '0');
      stage.style.setProperty('--my', '0');
    });
  }

  // スクロールで現れる: 下から 16px 浮かび上がる。並んだものは 120ms ずつずらす
  if (!still && 'IntersectionObserver' in window) {
    root.classList.add('js');
    const groups = ['.hero-text > *', '.stage', '.head > *', '.row-text > *', '.row > pre', '.codebox', '.bento > .card',
      '.cmds > div', '.status > .card', '.cta > *', '.band .table', '.doc-hero .wrap > *', '.track li', '.next a'];
    const done = e => {
      if (e.propertyName !== 'transform') return;
      const el = e.currentTarget;
      el.classList.remove('rv', 'in');
      el.style.removeProperty('--i');
      el.removeEventListener('transitionend', done);
    };
    const revealer = new IntersectionObserver(entries => {
      for (const e of entries) {
        if (!e.isIntersecting) continue;
        e.target.classList.add('in');
        revealer.unobserve(e.target);
      }
    }, { rootMargin: '0px 0px -8% 0px', threshold: 0.08 });
    const counts = new Map();
    for (const el of document.querySelectorAll(groups.join(','))) {
      if (el.classList.contains('rv')) continue;
      const i = counts.get(el.parentElement) || 0;
      counts.set(el.parentElement, i + 1);
      el.classList.add('rv');
      el.style.setProperty('--i', String(Math.min(i, 6)));
      el.addEventListener('transitionend', done);
      revealer.observe(el);
    }
  }

  // ページの切り替え: 同じサイトの別ページへ行くときは、いまのページを 300ms で消してから移る
  if (!still) {
    document.addEventListener('click', e => {
      const a = e.target.closest('a[href]');
      if (!a || e.defaultPrevented || e.button !== 0 || e.metaKey || e.ctrlKey || e.shiftKey || e.altKey) return;
      if (a.target === '_blank' || a.hasAttribute('download')) return;
      const url = new URL(a.href, location.href);
      if (url.origin !== location.origin || url.pathname === location.pathname) return;
      e.preventDefault();
      root.classList.add('leaving');
      setTimeout(() => { location.href = url.href; }, 300);
    });
    // 戻るボタンでキャッシュから戻ったときは、消したままにしない
    window.addEventListener('pageshow', () => root.classList.remove('leaving'));
  }
}
