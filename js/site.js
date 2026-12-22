// Two small things, nothing else runs on this site:
// 1. a "loading" line in each form box until the form has arrived, 2. copy buttons: <button data-copy="text">.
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
