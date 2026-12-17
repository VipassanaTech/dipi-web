<?php
// The seating section PDF ("Print this section", "on 2 sheets", "on 4 sheets") shrinks a wide plan to fit the paper.
// The PDF tool does not shrink the 1px seat borders: with the old seat size (borders added outside) a shrunk seat came
// out a little too wide, a 12-seat row held only 11, the first seat (A1) was left empty and every row moved by one
// seat (course 64814, Group 3, Dec 2026). The seat is now border-box in css/seating.css (borders inside its size).
// Checks: real grids drawn by the real PDF tool with the real seating.css at many sizes keep every row whole (no seat
// fewer, no seat more) with each person on their seat; and the real PDF page (one A4 and 2 sheets) for a made-up
// 12-seat-wide group.
// Run from the Drupal root: php7.4 sites/all/modules/dh_manageapp/tests/test-seat-pdf-row-wrap.php
require __DIR__ . '/lib.php';

$tmp = sys_get_temp_dir() . '/dh-seat-pdf-wrap-' . getmypid();
@mkdir($tmp);

// Text of a PDF, one string per printed line (pdftotext keeps the page layout).
function rw_lines($pdf) {
  $out = array();
  exec('pdftotext -layout ' . escapeshellarg($pdf) . ' - 2>/dev/null', $out);
  return $out;
}
// Seat labels (A1, L10 ...) on one printed line, left to right.
function rw_labels($line) {
  preg_match_all('/(?<![\w-])([A-Z]{1,2}\d{1,3})(?![\w-])/', $line, $m);
  return $m[1];
}
// TRUE when some printed line holds seat labels of two different rows: a seat has moved to another row.
function rw_wrapped($lines) {
  foreach ($lines as $l) {
    $rows = array();
    foreach (rw_labels($l) as $lab) $rows[preg_replace('/^[A-Z]+/', '', $lab)] = 1;
    if (count($rows) > 1) return TRUE;
  }
  return FALSE;
}

// ---------------------------------------------------------------------------------------------------------------
// 1. Real grids (dh_render_seat_grid) drawn by the real PDF tool, shrunk like the section PDF: every row stays whole.
$css = file_get_contents(DRUPAL_ROOT . '/' . drupal_get_path('module', 'dh_manageapp') . '/css/seating.css');
// The plan page's script shows the seat number from the background list and the person from the front list; the
// same here with CSS (this page has no script).
$hide = '.sortable-m .seatnumber,.sortable-f .seatnumber{visibility:hidden}'
  . '.bg-table-m .s-acco,.bg-table-f .s-acco,.bg-table-m .s-name,.bg-table-f .s-name,.bg-table-m .s-old-student,.bg-table-f .s-old-student,'
  . '.bg-table-m .s-age,.bg-table-f .s-age{visibility:hidden}';
// Front row full, each person named after their seat (NxA1 ...); rows 1 and 2 empty (seat numbers only).
function rw_grid($cols, $dir) {
  $seats = array();
  for ($c = 0; $c < $cols; $c++)
    $seats[0][$c] = array('a_id' => 900000 + $c, 'aa_chowky' => 0, 'aa_chair' => 0, 'aa_backrest' => 0, 'a_old' => 0, 'aa_section' => 'M',
      'aa_acco' => '1', 'aa_cell' => '', 'Full Name' => 'Nx' . dh_seat_label($c, 0, 1), 'Age' => 30, 'aa_seat_aid' => '');
  return dh_render_seat_grid($seats, $cols, 2, $dir, 'main-div', 1, array());
}
function rw_render($html, $zoom, $css, $hide, $tmp, $extra = '') {
  $page = '<html><head><style>' . $css . '</style><style>body{margin:0}' . $hide . $extra . '.rw{zoom:' . $zoom . '}</style></head><body><div class="rw">' . $html . '</div></body></html>';
  file_put_contents("$tmp/g.html", $page);
  @unlink("$tmp/g.pdf");
  exec('/usr/local/bin/wkhtmltopdf --page-width 900mm --page-height 300mm -T 0 -B 0 -L 0 -R 0 --disable-smart-shrinking -q '
    . escapeshellarg("$tmp/g.html") . ' ' . escapeshellarg("$tmp/g.pdf") . ' 2>/dev/null');
  return rw_lines("$tmp/g.pdf");
}
// Front-row seat numbers left to right, as they should print.
function rw_want($cols, $dir) {
  $w = array();
  for ($c = 0; $c < $cols; $c++) $w[] = dh_seat_label($c, 0, 1);
  return ($dir == LEFT_TO_RIGHT) ? $w : array_reverse($w);
}

// The check can see the problem: with the old seat size (borders added outside) a 12-seat row at zoom 0.6 wraps.
$old_cells = '.sortable-m .ui-state-default,.sortable-f .ui-state-default,.bg-table-m .ui-state-default,.bg-table-f .ui-state-default'
  . '{-webkit-box-sizing:content-box!important;box-sizing:content-box!important;width:140px!important;height:76px!important}';
t_ok(rw_wrapped(rw_render(rw_grid(12, RIGHT_TO_LEFT), 0.6, $css, $hide, $tmp, $old_cells)), 'old seat size: a 12-seat row at zoom 0.6 wraps (the check sees the problem)');

foreach (array(LEFT_TO_RIGHT => 'seats from the left', RIGHT_TO_LEFT => 'seats from the right') as $dir => $dname) {
  foreach (array(5, 8, 12, 14, 20) as $cols) {
    $bad = array();
    foreach (array(1, 0.9, 0.75, 0.6, 0.45, 0.3, 0.2) as $zoom) {
      $lines = rw_render(rw_grid($cols, $dir), $zoom, $css, $hide, $tmp);
      $front = $names = NULL;
      foreach ($lines as $l) {
        $labs = rw_labels($l);
        if ($labs && preg_replace('/^[A-Z]+/', '', $labs[0]) === '1') $front = $labs;
        if (preg_match_all('/Nx([A-Z]+1)\b/', $l, $nm) && count($nm[1]) > 1) $names = $nm[1];
      }
      if (rw_wrapped($lines) || $front !== rw_want($cols, $dir) || $names !== rw_want($cols, $dir))
        $bad[] = $zoom . ' (front row: ' . ($front ? implode(' ', $front) : 'none') . ')';
    }
    t_ok(!$bad, "$cols seats a row, $dname: every row whole and each person on their seat at zoom 1 to 0.2" . ($bad ? ' - wrong at ' . implode(', ', $bad) : ''));
  }
}

// ---------------------------------------------------------------------------------------------------------------
// 2. The real section PDF page for a made-up group 12 seats wide, 10 rows deep (one A4 shrinks it to about 0.6,
//    2 sheets to about 0.74).
foreach (array(1 => 'one A4 ("Print this section")', 2 => '"on 2 sheets"') as $sheets => $sname) {
  $pdf = shell_exec('php7.4 ' . escapeshellarg(__DIR__ . '/seat-pdf-runner.php') . ' ' . escapeshellarg(json_encode(array('sheets' => $sheets))) . ' 2>/dev/null');
  file_put_contents("$tmp/s.pdf", $pdf);
  t_ok(substr($pdf, 0, 5) === '%PDF-', "$sname: the page makes a PDF");
  $lines = rw_lines("$tmp/s.pdf");
  $front = array();
  foreach ($lines as $l) foreach (rw_labels($l) as $lab) if (preg_replace('/^[A-Z]+/', '', $lab) === '1') $front[$lab] = 1;
  ksort($front);
  t_eq(implode(' ', array_keys($front)), 'A1 B1 C1 D1 E1 F1 G1 H1 I1 J1 K1 L1', "$sname: all 12 front-row seats print");
  t_ok(!rw_wrapped($lines), "$sname: no seat wraps onto the next row");
}

array_map('unlink', glob("$tmp/*"));
@rmdir($tmp);
t_done();
