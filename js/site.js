// Four small things, nothing else runs on this site:
// 1. a "loading" line in each form box until the form has arrived, 2. copy buttons: <button data-copy="text">,
// 3. the newest mailbox numbers from counts.json (the page already holds the ones from its last build),
// 4. front page only: the number of downloads, from GitHub's public list of our releases.
Array.prototype.forEach.call(document.querySelectorAll('iframe.tally'), function (f) {
  var box = f.parentNode;
  box.classList.add('waiting');
  f.addEventListener('load', function () { box.classList.remove('waiting'); });
  setTimeout(function () { box.classList.remove('waiting'); }, 20000);
});
document.addEventListener('click', function (ev) {
  var b = ev.target.closest('[data-copy]');
  if (!b) return;
  var text = b.getAttribute('data-copy'), old = b.getAttribute('data-label') || b.textContent;
  b.setAttribute('data-label', old);
  function done(ok) { b.textContent = ok ? 'Copied' : 'Selected: press Ctrl+C'; setTimeout(function () { b.textContent = old; }, 2200); }
  function byHand() {            // older way: select the shown name, then ask the browser to copy the selection
    var el = document.getElementById(b.getAttribute('data-target') || ''), ok = false;
    if (el) { window.getSelection().selectAllChildren(el); try { ok = document.execCommand('copy'); } catch (e) { ok = false; } }
    done(ok);
  }
  if (navigator.clipboard && navigator.clipboard.writeText) { navigator.clipboard.writeText(text).then(function () { done(true); }, byHand); }
  else { byHand(); }
});
(function (me) {
  if (!me || !window.fetch || !document.querySelector('[data-mail]')) return;
  function whole(n) { return typeof n === 'number' && isFinite(n) && n >= 0 && Math.floor(n) === n; }
  fetch(new URL('../counts.json', me.src), { cache: 'no-cache' }).then(function (r) { return r.ok ? r.json() : null; }).then(function (d) {
    if (!d || !d.forms) return;
    Array.prototype.forEach.call(document.querySelectorAll('[data-mail]'), function (el) {
      var k = el.getAttribute('data-mail').split('.'), f = d.forms[k[0]], n;
      if (!f) return;
      n = f[k[1]];
      if (whole(n)) el.textContent = n;
    });
    Array.prototype.forEach.call(document.querySelectorAll('[data-mail-bar]'), function (el) {
      var f = d.forms[el.getAttribute('data-mail-bar')];
      if (f && whole(f.sent) && whole(f.read)) el.classList.toggle('clear', f.sent > 0 && f.read >= f.sent);
    });
  }).catch(function () {});       // offline or blocked: the numbers from the last build stay
})(document.currentScript);
(function (el) {
  if (!el || !window.fetch) return;
  fetch('https://api.github.com/repos/Cookie-oven/cookies-jar/releases?per_page=100', { credentials: 'omit' }).then(function (r) { return r.ok ? r.json() : null; }).then(function (list) {
    var n = 0;
    if (!Array.isArray(list)) return;
    list.forEach(function (v) { (v.assets || []).forEach(function (a) { if (/\.zip$/.test(a.name) && a.download_count > 0) n += a.download_count; }); });
    if (n) { el.textContent = n.toLocaleString('en-US'); el.parentNode.hidden = false; }
  }).catch(function () {});       // offline or blocked: the number from the last build stays
})(document.querySelector('[data-downloads]'));

// 4. a link to one gun on the Nerd page opens that gun
(function () {
  function show() {
    var el = document.getElementById(location.hash.slice(1));
    if (el && el.tagName === 'DETAILS') { el.open = true; el.scrollIntoView(); }
  }
  window.addEventListener('hashchange', show); show();
})();
