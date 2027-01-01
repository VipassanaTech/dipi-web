<?php
// Referral Center text too long (owner 1 Jan 2027, "fix it on local"). A referral added from an application fills
// "Referral Center" with the full centre name; "Dhamma Siddhapuri Vipassana Meditation Center Solapur" is 53 letters, but
// dh_referral.r_course_center held only 50 (the form allows 200), so the save failed with a database error and the page
// broke with no message (29 times for one centre user since 3 Nov 2026). The column now holds 200 letters, like the form.
// Needs deploy/2027-01-01-referral-center-length.sql applied. Made-up data in a rolled-back transaction.
// Run from the Drupal root: php7.4 sites/all/modules/dh_manageapp/tests/test-referral-center-length.php
require __DIR__ . '/lib.php';
require_once __DIR__ . '/test-referral-form-input.inc';

echo "Column size\n";
$len = (int) db_query("select character_maximum_length from information_schema.columns where table_schema = database() and table_name = 'dh_referral' and column_name = 'r_course_center'")->fetchField();
t_ok($len >= 200, "Referral Center column holds at least 200 letters (has $len)");
$src = file_get_contents(__DIR__ . '/../inc/referral.inc');
$p = strpos($src, "\$form[\$group]['r_course_center']");
t_ok($p !== FALSE && preg_match("/'#maxlength' => (\d+)/", substr($src, $p, 600), $m) && (int) $m[1] <= $len, 'the form never allows more than the column holds');

t_in_txn(function () {
  global $user;
  $keep = $user;
  $user = (object) array('uid' => 999999993, 'name' => 'zzq-refcentre', 'roles' => array(2 => 'authenticated user'));
  $centre = t_make_centre();
  $get = function ($r) { return db_query('select r_course_center, r_center from dh_referral where r_id = :r', array(':r' => $r))->fetchObject(); };
  $long = 'Dhamma Siddhapuri Vipassana Meditation Center Solapur';   // 53 letters, a real centre name (not personal data)
  $longest = str_repeat('Zzq centre name ', 12) . 'Zzq end.';    // 200 letters
  $e = '';
  try { $r = dh_referral_save(t_input(array('s_l_name' => 'refcentre', 'r_course_center' => $long)), array(), 0, 'center-referral', $centre); }
  catch (Throwable $x) { $r = 0; $e = get_class($x); }
  t_ok($r > 0, 'a new centre referral with a 53-letter Referral Center saves' . ($e ? " (got $e)" : ''));
  echo "Add\n";
  if ($r) {
    t_eq($get($r)->r_course_center, $long, 'the whole name is kept');
    t_eq((int) $get($r)->r_center, $centre, 'at the right centre');
  }
  echo "Edit\n";
  $e = '';
  try { if ($r) dh_referral_save(t_input(array('s_l_name' => 'refcentre', 'r_course_center' => $longest)), array(), $r, 'center-referral', $centre); }
  catch (Throwable $x) { $e = get_class($x); }
  t_ok($r && $e === '' && $get($r)->r_course_center === $longest, 'an edit to a 200-letter Referral Center saves' . ($e ? " (got $e)" : ''));
  $user = $keep;
});
t_done();
