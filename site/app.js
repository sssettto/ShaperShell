// Put the installers' addresses here on release day.
const downloads = { mac: 'https://github.com/sssettto/Unbox/releases/download/v0.1.0/Unbox-0.1.0-arm64.pkg', win: null };
for (const [os, url] of Object.entries(downloads)) {
  if (!url) continue;
  const line = document.querySelector(`[data-download=${os}]`), link = document.createElement('a');
  link.className = 'button';
  link.href = url;
  link.textContent = `Download for ${line.querySelector('h2').textContent}`;
  line.querySelector('.status').replaceWith(link);
  line.querySelector('.steps')?.removeAttribute('hidden');
}
// The line about what's still to come: about both, then the one that's left, then gone.
const pending = document.querySelector('.pending'), waitingFor = Object.keys(downloads).filter(os => !downloads[os]);
if (!waitingFor.length) pending.remove();
else if (waitingFor.length === 1) {
  const name = document.querySelector(`[data-download=${waitingFor[0]}] h2`).textContent;
  pending.firstChild.data = `When the ${name} version is ready, it’ll be here and on `;
}
