<?php
// The seating pages (main plan, group plan, the AT Portal's read-only plan) keep every seat row whole at any browser
// zoom. A seat's 1px borders cannot be thinner than one screen dot, so when the browser was zoomed out (or a screen
// with no display scaling was used) each seat came out a little wider than 142px: a full row no longer fitted and the
// last seat dropped to the next row, moving every row by one seat (seen Dec 2026). The pages are drawn in Chrome at
// zoom 50% to 200% (screen scale x browser zoom); every grid row must hold all its seats, and each person must sit
// exactly on their seat number (the people list lies over the seat-number list).
// Run from the Drupal root: php7.4 sites/all/modules/dh_manageapp/tests/test-seat-page-zoom.php
require __DIR__ . '/lib.php';

$chrome = '/usr/bin/google-chrome';
t_ok(is_executable($chrome), 'Chrome is installed (this test draws the pages in it)');
$tmp = sys_get_temp_dir() . '/dh-seat-page-zoom-' . getmypid();
@mkdir($tmp);

// Measures every seat grid once the page has loaded: seats in each drawn row, and how far each person is from
// their seat number. Written to <body data-res="..."> so --dump-dom can read it.
$measure = <<<'JS'
<script>window.addEventListener("load", function () { setTimeout(function () {
  var grids = [];
  document.querySelectorAll(".main-div, .chowky-div").forEach(function (d) {
    var fg = d.querySelector("ul[class^=sortable]"), bg = d.querySelector("ul[class^=bg-table]"), btn = d.querySelector(".add-row");
    if (!fg || !bg || !btn) return;
    var cols = parseInt(btn.value, 10), f = fg.children, b = bg.children, rows = {}, off = 0;
    for (var i = 0; i < f.length; i++) {
      var rf = f[i].getBoundingClientRect(), rb = b[i] ? b[i].getBoundingClientRect() : {left: 1e9, top: 1e9};
      var t = Math.round(rf.top * 2) / 2;
      rows[t] = (rows[t] || 0) + 1;
      off = Math.max(off, Math.abs(rf.left - rb.left), Math.abs(rf.top - rb.top));
    }
    var counts = Object.keys(rows).sort(function (x, y) { return x - y; }).map(function (k) { return rows[k]; });
    grids.push({cols: cols, seats: f.length, rows: counts, off: Math.round(off * 100) / 100});
  });
  document.body.setAttribute("data-res", JSON.stringify({dpr: window.devicePixelRatio, grids: grids}));
}, 300); });</script>
JS;

function pz_measure($chrome, $html, $dpr, $css, $measure, $tmp) {
  $html = preg_replace('#</head>#i', ($css ? '<style>' . $css . '</style>' : '') . '</head>', $html, 1);
  file_put_contents("$tmp/p.html", preg_replace('#</body>#i', $measure . '</body>', $html, 1));
  $dom = shell_exec(escapeshellarg($chrome) . ' --headless=new --disable-gpu --no-sandbox --force-device-scale-factor=' . $dpr
    . ' --window-size=2600,1800 --virtual-time-budget=8000 --dump-dom ' . escapeshellarg("file://$tmp/p.html") . ' 2>/dev/null');
  return preg_match('/data-res="([^"]*)"/', (string) $dom, $m) ? json_decode(html_entity_decode($m[1]), TRUE) : NULL;
}
// '' when every grid row holds all its seats and each person is on their seat number; else what is wrong.
function pz_problems($res) {
  if (!$res || empty($res['grids'])) return 'nothing measured';
  $bad = array();
  foreach ($res['grids'] as $g) {
    $want = array_fill(0, (int) ($g['seats'] / max(1, $g['cols'])), $g['cols']);
    if ($g['rows'] !== $want) $bad[] = $g['cols'] . '-seat grid rows ' . implode('/', $g['rows']);
    if ($g['off'] > 0.5) $bad[] = $g['cols'] . '-seat grid people off their seat by ' . $g['off'] . 'px';
  }
  return implode('; ', $bad);
}
// The seat size before the fix (content-box: the borders added on the outside).
$old_cells = '.sortable-m .ui-state-default,.sortable-f .ui-state-default,.bg-table-m .ui-state-default,.bg-table-f .ui-state-default'
  . '{-webkit-box-sizing:content-box!important;box-sizing:content-box!important;width:140px!important;height:76px!important}';

$pages = array('main' => 'main plan page', 'group' => 'group plan page', 'at' => 'AT Portal read-only plan');
$html = array();
foreach ($pages as $p => $pname) {
  $html[$p] = (string) shell_exec('php7.4 ' . escapeshellarg(__DIR__ . '/seat-pdf-runner.php') . ' ' . escapeshellarg(json_encode(array('page' => $p))) . ' 2>/dev/null');
  t_ok(strpos($html[$p], 'class="sortable-') !== FALSE && strpos($html[$p], 'seating.css') !== FALSE, "$pname: made, with seat grids and the seating style");
}

// The check can see the problem: with the old seat size, a 12-seat row breaks at 67%.
$r = pz_measure($chrome, $html['main'], 0.67, $old_cells, $measure, $tmp);
t_ok(strpos(pz_problems($r), '12-seat grid rows') !== FALSE, 'with the old seat size the 12-seat row breaks at 67% (the check sees the problem): ' . pz_problems($r));

foreach ($pages as $p => $pname) {
  $r1 = pz_measure($chrome, $html[$p], 1, '', $measure, $tmp);
  $cols = array();
  foreach (($r1 ? $r1['grids'] : array()) as $g) $cols[] = $g['cols'];
  sort($cols);
  t_eq($cols, array(8, 12), "$pname: the Female (8 seats) and Male (12 seats) grids are drawn");
  $bad = array();
  foreach (array(0.5, 0.67, 0.75, 0.8, 0.9, 1, 1.1, 1.25, 1.5, 2) as $dpr) {
    $why = pz_problems(pz_measure($chrome, $html[$p], $dpr, '', $measure, $tmp));
    if ($why !== '') $bad[] = ($dpr * 100) . '%: ' . $why;
  }
  t_ok(!$bad, "$pname: every row whole and each person on their seat at zoom 50% to 200%" . ($bad ? ' - ' . implode(' | ', $bad) : ''));
}

array_map('unlink', glob("$tmp/*"));
@rmdir($tmp);
t_done();
