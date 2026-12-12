// UFC3MONS site: platform choice, captures, background motion, top bar, bars, language memory.
// Without JS the page still works: Windows and Reborn shown, thumbnails open the full image.
(function () {
  var root = document.documentElement;
  root.classList.add('js');
  var store = { get: function (k) { try { return localStorage.getItem(k); } catch (e) { return null; } },
                set: function (k, v) { try { localStorage.setItem(k, v); } catch (e) {} } };
  var reduce = window.matchMedia('(prefers-reduced-motion: reduce)');

  // Language: remember the visitor's explicit choice; the English root follows it.
  document.querySelectorAll('.lang a[hreflang]').forEach(function (a) {
    a.addEventListener('click', function () { store.set('ufc3mons-lang', a.getAttribute('hreflang')); });
  });

  // Platform: drives the download button, its note and the requirements row.
  function setPlatform(p) {
    root.dataset.platform = p;
    document.querySelectorAll('[data-for-platform]').forEach(function (el) { el.hidden = el.dataset.forPlatform !== p; });
    document.querySelectorAll('.os-pill').forEach(function (el) { el.classList.toggle('on', el.dataset.os === p); });
  }
  var saved = store.get('ufc3mons-platform');
  var guess = /Linux|X11|CrOS/.test(navigator.userAgent) && !/Android/.test(navigator.userAgent) ? 'linux' : 'windows';
  var start = saved === 'linux' || saved === 'windows' ? saved : guess;
  document.querySelectorAll('input[name="platform"]').forEach(function (r) {
    r.checked = r.value === start;
    r.addEventListener('change', function () { if (r.checked) { setPlatform(r.value); store.set('ufc3mons-platform', r.value); } });
  });
  setPlatform(start);

  // Captures: edition switch and the thumbnail strip feeding the large stage.
  var reels = document.querySelectorAll('.reel');
  document.querySelectorAll('input[name="edition"]').forEach(function (r) {
    r.addEventListener('change', function () {
      if (!r.checked) return;
      reels.forEach(function (reel) {
        var on = reel.dataset.edition === r.value;
        reel.hidden = !on;
        reel.classList.remove('entering');
        if (on) { void reel.offsetWidth; reel.classList.add('entering'); }
      });
    });
  });
  reels.forEach(function (reel) {
    var stage = reel.querySelector('.stage img');
    reel.querySelectorAll('.thumb').forEach(function (th) {
      th.setAttribute('role', 'button');
      th.setAttribute('aria-pressed', String(th.getAttribute('aria-current') === 'true'));
      th.addEventListener('click', function (e) {
        e.preventDefault();
        if (th.getAttribute('aria-current') === 'true') return;
        reel.querySelectorAll('.thumb').forEach(function (o) { o.removeAttribute('aria-current'); o.setAttribute('aria-pressed', 'false'); });
        th.setAttribute('aria-current', 'true'); th.setAttribute('aria-pressed', 'true');
        var swap = function () { stage.src = th.dataset.src; stage.alt = th.dataset.alt; stage.classList.remove('out'); };
        if (reduce.matches) { swap(); return; }
        stage.classList.add('out');
        setTimeout(swap, 250);
      });
      th.addEventListener('keydown', function (e) { if (e.key === ' ') { e.preventDefault(); th.click(); } });
    });
  });

  // Background motion: pausable, and only offered when the visitor allows motion.
  var hero = document.querySelector('.hero');
  var motion = document.querySelector('.motion');
  if (hero && motion && !reduce.matches) {
    motion.hidden = false;
    var setPaused = function (p) {
      hero.classList.toggle('paused', p);
      motion.setAttribute('aria-pressed', String(p));
      motion.textContent = p ? motion.dataset.play : motion.dataset.pause;
    };
    setPaused(store.get('ufc3mons-motion') === 'off');
    motion.addEventListener('click', function () {
      var p = !hero.classList.contains('paused');
      setPaused(p); store.set('ufc3mons-motion', p ? 'off' : 'on');
    });
  }

  // Top bar turns solid once the arena scrolls away.
  var bar = document.querySelector('.bar-top');
  if (bar && hero && 'IntersectionObserver' in window) {
    new IntersectionObserver(function (es) { bar.classList.toggle('solid', !es[0].isIntersecting); },
      { rootMargin: '-64px 0px 0px 0px' }).observe(hero.querySelector('.hero-grid') || hero);
  } else if (bar) { bar.classList.add('solid'); }

  // Bars grow once when their chart comes into view.
  var figs = document.querySelectorAll('.bench figure');
  if ('IntersectionObserver' in window) {
    var io = new IntersectionObserver(function (es) {
      es.forEach(function (e) { if (e.isIntersecting) { e.target.classList.add('seen'); io.unobserve(e.target); } });
    }, { threshold: .2 });
    figs.forEach(function (f) { io.observe(f); });
  } else { figs.forEach(function (f) { f.classList.add('seen'); }); }
})();
