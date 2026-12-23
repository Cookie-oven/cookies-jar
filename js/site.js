// Three small things, nothing else runs on this site:
// 1. a "loading" line in each form box until the form has arrived, 2. copy buttons: <button data-copy="text">,
// 3. the newest mailbox numbers from counts.json (the page already holds the ones from its last build).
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
      if (k[0] === 'changed') {
        var m = /^(\d{4})-(\d\d)-(\d\d)$/.exec(d.changed);
        if (m) el.textContent = Number(m[3]) + ' ' + ['Jan', 'Feb', 'Mar', 'Apr', 'May', 'Jun', 'Jul', 'Aug', 'Sep', 'Oct', 'Nov', 'Dec'][m[2] - 1] + ' ' + m[1];
        return;
      }
      if (!f) return;
      n = k[1] === 'waiting' ? f.sent - f.read : f[k[1]];
      if (whole(n)) el.textContent = n;
    });
    Array.prototype.forEach.call(document.querySelectorAll('[data-mail-bar]'), function (el) {
      var f = d.forms[el.getAttribute('data-mail-bar')];
      if (f && whole(f.sent) && whole(f.read)) { el.max = Math.max(1, f.sent); el.value = f.read; }
    });
  }).catch(function () {});       // offline or blocked: the numbers from the last build stay
})(document.currentScript);
