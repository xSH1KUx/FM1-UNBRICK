'use strict';

// Standard Pages URLs follow the repository after an account rename.
const owner = location.hostname.match(/^([a-z0-9-]+)\.github\.io$/i);
if (owner) {
  for (const link of document.querySelectorAll('a[data-repo]')) {
    link.href = 'https://github.com/' + owner[1] + '/FM1-UNBRICK' + link.dataset.repo;
  }
}

const ru = document.documentElement.lang === 'ru';
const feedback = document.querySelector('#feedback');
for (const button of document.querySelectorAll('.cmd button')) {
  const code = button.closest('.cmd').querySelector('code');
  const label = button.querySelector('span');
  const idle = label.textContent;
  button.hidden = false;
  let timer;
  button.addEventListener('click', async () => {
    clearTimeout(timer);
    feedback.textContent = '';
    try {
      await navigator.clipboard.writeText(code.textContent);
      label.textContent = ru ? 'Скопировано' : 'Copied';
      feedback.textContent = label.textContent;
      button.classList.add('ok');
    } catch {
      // Clipboard access may be unavailable in a local file.
      const selection = window.getSelection();
      const range = document.createRange();
      range.selectNodeContents(code);
      selection.removeAllRanges();
      selection.addRange(range);
      label.textContent = 'Ctrl+C';
      feedback.textContent = ru ? 'Текст выделен. Нажми Ctrl+C.' : 'Text selected. Press Ctrl+C to copy.';
    }
    timer = setTimeout(() => {
      label.textContent = idle;
      button.classList.remove('ok');
    }, 2400);
  });
}

const menu = document.querySelector('details.mobile');
document.addEventListener('click', event => {
  if (menu.open && (!menu.contains(event.target) || event.target.closest('a'))) menu.open = false;
});
document.addEventListener('keydown', event => {
  if (event.key === 'Escape' && menu.open) {
    menu.open = false;
    menu.querySelector('summary').focus();
  }
});
document.addEventListener('focusin', event => {
  if (menu.open && !menu.contains(event.target)) menu.open = false;
});

const language = document.querySelector('#switch');
const otherPage = language.getAttribute('href');
const headings = [...document.querySelectorAll('#start, article section, #other')];
const links = [...document.querySelectorAll('nav .jump')];
const progress = document.querySelector('.progress');
let previous;
let scheduled = false;

function updatePosition() {
  scheduled = false;
  const distance = document.documentElement.scrollHeight - innerHeight;
  const ratio = distance > 0 ? Math.max(0, Math.min(1, scrollY / distance)) : 0;
  progress.style.transform = 'scaleX(' + ratio + ')';
  const current = headings.filter(el => el.getBoundingClientRect().top <= 126).pop();
  const anchor = current ? current.id : 'top';
  if (anchor === previous) return;
  previous = anchor;
  language.href = otherPage + (anchor === 'top' ? '' : '#' + anchor);
  for (const link of links) {
    if (link.hash === '#' + (anchor === 'other' ? 'usb' : anchor)) link.setAttribute('aria-current','location');
    else link.removeAttribute('aria-current');
  }
}
function scheduleUpdate() {
  if (!scheduled) {
    scheduled = true;
    requestAnimationFrame(updatePosition);
  }
}
for (const event of ['scroll', 'resize', 'load', 'pageshow', 'hashchange']) {
  window.addEventListener(event, scheduleUpdate, { passive: true });
}
updatePosition();
