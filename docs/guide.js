'use strict';

// Use the current Pages owner after a GitHub account rename or a fork.
const owner = location.hostname.match(/^([a-z0-9-]+)\.github\.io$/i);
if (owner) {
  for (const a of document.querySelectorAll('a[data-repo]')) {
    a.href = 'https://github.com/' + owner[1] + '/FM1-UNBRICK' + a.dataset.repo;
  }
}

const ru = document.documentElement.lang === 'ru';
for (const btn of document.querySelectorAll('.cmd button')) {
  btn.hidden = false;
  const idle = btn.textContent;
  const code = btn.previousElementSibling;
  const select = () => {
    const range = document.createRange();
    range.selectNodeContents(code);
    const selection = window.getSelection();
    selection.removeAllRanges();
    selection.addRange(range);
  };
  let timer;
  btn.setAttribute('aria-live', 'polite');
  btn.addEventListener('click', async () => {
    clearTimeout(timer);
    try {
      await navigator.clipboard.writeText(code.textContent);
      btn.textContent = ru ? 'Скопировано' : 'Copied';
    } catch {
      select();
      btn.textContent = 'Ctrl+C';
    }
    timer = setTimeout(() => { btn.textContent = idle; }, 2000);
  });
}

const chapters = Array.from(document.querySelectorAll('article section'));
const links = Array.from(document.querySelectorAll('nav a[href^="#"]'));
const lang = document.getElementById('switch');
const page = lang.getAttribute('href');
let old = -2;
function syncNav() {
  let current = -1;
  for (let i = 0; i < chapters.length; i++) {
    if (chapters[i].getBoundingClientRect().top < 140) current = i;
  }
  if (current === old) return;
  old = current;
  links.forEach((link, i) => {
    if (i === current) link.setAttribute('aria-current', 'location');
    else link.removeAttribute('aria-current');
  });
  lang.href = page + (current < 0 ? '' : '#' + chapters[current].id);
}
window.addEventListener('scroll', syncNav, {passive:true});
window.addEventListener('resize', syncNav);
syncNav();
