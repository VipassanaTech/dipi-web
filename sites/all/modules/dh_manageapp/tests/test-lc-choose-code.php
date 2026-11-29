<?php
// The student's choose-teacher link (29 Nov 2026): its one-time code (dh_applicant_lc.al_choose_auth) works only while the
// application waits at the centre in R-ATTransfer. The moment the application leaves R-ATTransfer - by any page, the
// app, the email pages or a script - the database deletes the code (trigger dh_applicant_au_choose,
// deploy/2026-11-29-lc-choose-code-trigger.sql), so an old link never works again; a new return makes a new code
// (and a new letter). The one-time clean-up (deploy/2026-11-29-lc-choose-codes-clear.sql) deletes the codes of
// applications that left R-ATTransfer before the trigger existed.
// Made-up applicants in a transaction that is always rolled back.
// Run: php7.4 sites/all/modules/dh_manageapp/tests/test-lc-choose-code.php
require __DIR__ . '/lib.php';

$code = function ($id) { return db_query("select al_choose_auth from dh_applicant_lc where al_applicant = :a", array(':a' => $id))->fetchField(); };
$status = function ($id, $s) { db_update('dh_applicant')->fields(array('a_status' => $s, 'a_updated_by' => 15))->condition('a_id', $id)->execute(); };

t_eq((int) db_query("select count(*) from information_schema.triggers where trigger_schema = database() and trigger_name = 'dh_applicant_au_choose'
  and event_object_table = 'dh_applicant' and action_timing = 'AFTER' and event_manipulation = 'UPDATE'")->fetchField(), 1, 'K0 trigger dh_applicant_au_choose is there (AFTER UPDATE on dh_applicant)');

t_in_txn(function () use ($code, $status) {
  $course = t_make_course(array('c_start' => date('Y-m-d', strtotime('+20 days')), 'c_end' => date('Y-m-d', strtotime('+65 days'))));
  $new = function ($st, $c) use ($course) {
    $id = t_make_applicant($course, array('a_attended' => 0, 'a_status' => $st));
    db_insert('dh_applicant_lc')->fields(array('al_applicant' => $id, 'al_recommending' => 'Zzq Recoteacher', 'al_recommending_approved' => 'Transfer to Registrar',
      'al_area_at' => '', 'al_area_at_approved' => 'Pending', 'al_choose_auth' => $c))->execute();
    return $id;
  };

  $a = $new('R-ATTransfer', 'zzqCODEaaaaaaaaaaaa1');
  $status($a, 'R-ATReview');
  t_eq($code($a), NULL, 'K1 R-ATTransfer -> R-ATReview: the code is deleted');
  $b = $new('R-ATTransfer', 'zzqCODEbbbbbbbbbbbb2');
  $status($b, 'Cancelled');
  t_eq($code($b), NULL, 'K2 R-ATTransfer -> Cancelled: the code is deleted');
  $c = $new('R-ATTransfer', 'zzqCODEcccccccccccc3');
  db_update('dh_applicant')->fields(array('a_internal_note' => 'zzq note', 'a_updated_by' => 15))->condition('a_id', $c)->execute();
  $status($c, 'R-ATTransfer');
  t_eq($code($c), 'zzqCODEcccccccccccc3', 'K3 still in R-ATTransfer (other fields saved): the code stays');
  $d = $new('R-ATReview', 'zzqCODEdddddddddddd4');
  $status($d, 'R-ATTransfer');
  t_eq($code($d), 'zzqCODEdddddddddddd4', 'K4 moving INTO R-ATTransfer does not touch the code (the "Returned" letter makes it)');
  $e = $new('A-ATReview', 'zzqCODEeeeeeeeeeeee5');
  $status($e, 'Received');
  t_eq($code($e), 'zzqCODEeeeeeeeeeeee5', 'K5 a status change that does not leave R-ATTransfer: the trigger leaves the code (the one-time clean-up deletes old ones)');
  t_eq(db_query("select a_status from dh_applicant where a_id = :a", array(':a' => $a))->fetchField(), 'R-ATReview', 'K6 the status change itself is saved as usual');
  t_eq((int) db_query("select count(*) from dh_log where l_identifier = :a and l_msg = 'Status changed from R-ATTransfer To R-ATReview'", array(':a' => (string) $a))->fetchField(), 1,
    'K7 ... and logged as usual (the existing status trigger still runs)');

  // the one-time clean-up: deletes the codes of applications not in R-ATTransfer, keeps the waiting ones
  $sql = file_get_contents(DRUPAL_ROOT . '/sites/all/modules/dh_manageapp/deploy/2026-11-29-lc-choose-codes-clear.sql');
  t_ok(preg_match('/^-- CLEAR\s*\n(update .*?;)/msi', (string) $sql, $m) === 1, 'K8 the clean-up file has its CLEAR statement');
  $f = $new('R-ATTransfer', 'zzqCODEffffffffffff6');
  db_query(isset($m[1]) ? $m[1] : 'select 1');
  t_eq(array($code($e), $code($f)), array(NULL, 'zzqCODEffffffffffff6'), 'K9 clean-up: the old code (A-ATReview -> Received) is deleted; the waiting one (R-ATTransfer) stays');
});
t_done();
