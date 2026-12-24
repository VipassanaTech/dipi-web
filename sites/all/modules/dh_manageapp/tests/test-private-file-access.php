<?php
// Private files (/system/files/...) open only for the right centre, not on role alone.
// Run from the Drupal root: php7.4 sites/all/modules/dh_manageapp/tests/test-private-file-access.php
// Made-up centres, users, letters and applicants inside a rolled-back transaction; made-up files are removed at the end.
require __DIR__ . '/lib.php';

echo "Private file access\n";

$made = array();       // files this test created (removed at the end)
$made_dirs = array();  // folders this test created (removed at the end, deepest first)

function pf_put($uri, &$made, &$made_dirs) {
  $dir = drupal_dirname($uri);
  $parts = array();
  $d = $dir;
  while (!is_dir($d)) { $parts[] = $d; $d = drupal_dirname($d); }
  foreach (array_reverse($parts) as $p) { drupal_mkdir($p); $made_dirs[] = $p; }
  file_put_contents($uri, '%PDF-1.4 zzqtest');
  $made[] = $uri;
  return $uri;
}

// A made-up signed-in user: roles by name, optional centre rows.
function pf_user($uid, $role_names) {
  $roles = array(DRUPAL_AUTHENTICATED_RID => 'authenticated user');
  foreach ($role_names as $name) {
    $rid = db_query("select rid from role where name = :n", array(':n' => $name))->fetchField();
    if (!$rid) { t_ok(FALSE, "role '$name' exists locally"); continue; }
    $roles[$rid] = $name;
  }
  return (object) array('uid' => $uid, 'name' => 'zzqtest' . $uid, 'roles' => $roles);
}
function pf_map($uid, $centre, $deleted = 0) {
  db_insert('dh_user_center')->fields(array('uc_user' => $uid, 'uc_center' => $centre, 'uc_deleted' => $deleted,
    'uc_created_by' => 0, 'uc_updated' => date('Y-m-d H:i:s'), 'uc_updated_by' => 0))->execute();
}
function pf_letter($centre, $attachment, $deleted = 0) {
  return (int) db_insert('dh_letter')->fields(array('l_center' => $centre, 'l_event' => 'zzqtest', 'l_name' => 'Zzqtest letter',
    'l_subject' => 'Zzqtest', 'l_body' => 'Zzqtest', 'l_attachment' => $attachment, 'l_deleted' => $deleted,
    'l_created_by' => 0, 'l_updated' => date('Y-m-d H:i:s'), 'l_updated_by' => 0))->execute();
}
// What the access rule says for one stored path: TRUE (open), FALSE (refuse) or NULL (not ours).
function pf_decide($account, $target) {
  $GLOBALS['user'] = $account;
  drupal_static_reset('user_access');
  return _dh_private_file_decision($target);
}
// The whole Drupal answer for one uri: TRUE if the file would be sent.
function pf_sent($account, $uri) {
  $GLOBALS['user'] = $account;
  drupal_static_reset('user_access');
  return count(file_download_headers($uri)) > 0;
}

if (!function_exists('_dh_private_file_decision')) {
  t_ok(FALSE, '_dh_private_file_decision() exists');
}

$old_user = $GLOBALS['user'];
t_in_txn(function () use (&$made, &$made_dirs) {
  $A = t_make_centre();
  $B = t_make_centre();
  $courseA = t_make_course(array('c_center' => $A));
  $fem = t_make_applicant($courseA, array('a_gender' => 'F'));
  $male = t_make_applicant($courseA, array('a_gender' => 'M'));
  $r = mt_rand(100000, 999999);

  // Users (made-up uids far above real ones).
  $uA = pf_user(990000001, array('Centre Admin'));            pf_map(990000001, $A);
  $uB = pf_user(990000002, array('Centre Admin'));            pf_map(990000002, $B);
  $uAll = pf_user(990000003, array('administrator'));
  $uDZ = pf_user(990000004, array('Day Zero User'));          pf_map(990000004, $A);
  $uDZM = pf_user(990000005, array('Day Zero User', 'Male Applications')); pf_map(990000005, $A);
  $uNoPdf = pf_user(990000006, array('Female Applications')); pf_map(990000006, $A);
  $uAT = pf_user(990000007, array('AT Portal'));
  $uGone = pf_user(990000008, array('Centre Admin'));         pf_map(990000008, $A, 1);

  // Letters: centre A uses a file kept in centre B's folder (copied letters, like Khetta 2 from centre 32),
  // stored once in each of the two forms DIPI writes.
  $sharedT = "letters/$B/zzqtest-shared-$r.pdf";
  $shared2T = "letters/$B/zzqtest-shared2-$r.pdf";
  pf_letter($A, "private:///$sharedT");
  pf_letter($A, "private://$shared2T", 1);   // a deleted letter of A still counts as A's file

  echo "-- letters\n";
  t_eq(pf_decide($uA, "letters/$A/x.pdf"), TRUE, "own centre's pdf opens");
  t_eq(pf_decide($uA, "letters/$B/x.pdf"), FALSE, "another centre's pdf is refused");
  t_eq(pf_decide($uA, $sharedT), TRUE, "a file in B's folder used by a letter of A opens for A (private:/// form)");
  t_eq(pf_decide($uA, $shared2T), TRUE, "same with the private:// form and a deleted letter");
  t_eq(pf_decide($uB, $sharedT), TRUE, "B can open its own folder's file");
  t_eq(pf_decide($uB, "letters/$A/x.pdf"), FALSE, "B cannot open A's file");
  t_eq(pf_decide($uAll, "letters/$B/x.pdf"), TRUE, "'access all centres' opens any centre");
  t_eq(pf_decide($uGone, "letters/$A/x.pdf"), FALSE, "a removed centre mapping (uc_deleted=1) does not count");
  t_eq(pf_decide($uNoPdf, "letters/$A/x.pdf"), FALSE, "centre mapping without the file permission is refused");
  t_eq(pf_decide($uNoPdf, "letters/$A/x.jpg"), FALSE, "same for photos");
  t_eq(pf_decide($uDZ, "letters/$A/x.jpg"), TRUE, "jpg needs 'access application photos'");
  t_eq(pf_decide($uDZ, "letters/$A/x.docx"), TRUE, "docx needs 'access application pdf'");
  t_eq(pf_decide($uAT, "letters/$A/x.pdf"), FALSE, "an AT with no centre mapping is refused");
  t_eq(pf_decide($uA, "letters/$A/x.exe"), FALSE, "an unknown file type is refused");
  t_eq(pf_decide($uA, "letters/abc/x.pdf"), FALSE, "a non-number centre folder is refused");
  t_eq(pf_decide($uA, "letters/x.pdf"), FALSE, "a file with no centre folder is refused");

  echo "-- applications, photos, reports\n";
  t_eq(pf_decide($uA, "applications/$A/$courseA/app-$fem.pdf"), TRUE, "own centre's application pdf opens");
  t_eq(pf_decide($uA, "photo-id/$A/$courseA/app-$fem.jpg"), TRUE, "own centre's applicant photo opens");
  t_eq(pf_decide($uB, "applications/$A/$courseA/app-$fem.pdf"), FALSE, "another centre's application is refused");
  t_eq(pf_decide($uB, "applications/$B/$courseA/app-$fem.pdf"), FALSE, "decided by the application, not the folder name");
  t_eq(pf_decide($uDZ, "applications/$A/$courseA/app-$fem.pdf"), FALSE, "no 'access female': female application refused");
  t_eq(pf_decide($uDZM, "applications/$A/$courseA/app-$male.pdf"), TRUE, "'access male': male application opens");
  t_eq(pf_decide($uDZM, "applications/$A/$courseA/app-$fem.pdf"), FALSE, "'access male' only: female application refused");
  t_eq(pf_decide($uA, "applications/$A/$courseA/other.pdf"), FALSE, "no application number in the name: refused");
  t_eq(pf_decide($uA, "applications/$A/$courseA/app-999999999.pdf"), FALSE, "an application that does not exist: refused");
  t_eq(pf_decide($uNoPdf, "applications/$A/$courseA/app-$fem.pdf"), FALSE, "no 'access application pdf': refused");
  t_eq(pf_decide($uA, "reports/$A/2026/report-Day11-$courseA.pdf"), TRUE, "own centre's report opens");
  t_eq(pf_decide($uB, "reports/$A/2026/report-Day11-$courseA.pdf"), FALSE, "another centre's report is refused");

  echo "-- admin bulk mail, teacher photos, app files\n";
  t_eq(pf_decide($uA, "admin-bulk-mail/10/x.pdf"), FALSE, "bulk-mail attachment refused without 'admin mass mail'");
  t_eq(pf_decide($uAll, "admin-bulk-mail/10/x.pdf"), TRUE, "bulk-mail attachment opens for 'admin mass mail'");
  t_eq(pf_decide($uAll, "teacher-photo/t-1.jpg"), FALSE, "teacher photos never open this way (AT Book page has its own check)");
  t_eq(pf_decide($uA, "teacher-photo/t-1.jpg"), FALSE, "same for centre staff");
  t_eq(pf_decide($uAll, "dipi-app/dipi-app-1.1.9.apk"), FALSE, "app files never open this way (/dipi-app has its own page)");

  echo "-- not ours: left to Drupal's own rules\n";
  t_eq(pf_decide($uA, "2024-04/x.pdf"), NULL, "a dated upload folder (page attachments) gets no answer");
  t_eq(pf_decide($uA, "zzqtest/x.pdf"), NULL, "an unknown folder gets no answer");
  t_eq(pf_decide($uA, "x.pdf"), NULL, "a loose file gets no answer");

  echo "-- whole download answer, real made-up files\n";
  $own = pf_put("private://letters/$A/zzqtest-own-$r.pdf", $made, $made_dirs);
  pf_put("private://$sharedT", $made, $made_dirs);
  $unknown = pf_put("private://zzqtest-unknown-$r/x.pdf", $made, $made_dirs);
  t_ok(pf_sent($uA, $own), "own centre's attachment is sent");
  t_ok(!pf_sent($uB, $own), "another centre's attachment is not sent");
  t_ok(pf_sent($uA, "private:///$sharedT"), "the shared (copied-letter) attachment is sent to A");
  t_ok(!pf_sent($uB, "private://letters/$B/../$A/zzqtest-own-$r.pdf"), "a '..' path is judged by where the file really is");
  t_ok(!pf_sent($uA, $unknown), "an unknown folder's file is no longer sent on role alone");
  $GLOBALS['user'] = $uA; drupal_static_reset('user_access');
  t_eq(dh_manageapp_file_download($unknown), NULL, "the hook stays silent (not -1) for unknown folders");
  t_eq(dh_manageapp_file_download($own), array('Content-Type' => 'application/pdf', 'Content-Length' => filesize($own),
    'Content-disposition' => 'inline; filename="zzqtest-own-' . $r . '.pdf"', 'Cache-Control' => 'private'), "pdf headers unchanged");
  $GLOBALS['user'] = $uB; drupal_static_reset('user_access');
  t_eq(dh_manageapp_file_download($own), -1, "the hook says no (-1) for another centre's attachment");

  $tmp = 'temporary://zzqtest-' . $r . '.jpg';
  file_put_contents($tmp, 'zzqtest'); $made[] = $tmp;
  $GLOBALS['user'] = $uA; drupal_static_reset('user_access');
  t_eq(dh_manageapp_file_download($tmp), NULL, "temporary files get no answer from this hook");
  t_ok(!pf_sent($uA, $tmp), "a temporary file is not sent on role alone");

  $photos = glob(drupal_realpath('private://') . '/teacher-photo/t-*.jpg');
  if ($photos) {
    t_ok(!pf_sent($uAll, 'private://teacher-photo/' . basename($photos[0])), "a real local teacher photo is not sent this way");
  }
  else {
    echo "  (no local teacher photo file: real-file photo check skipped)\n";
  }
});
$GLOBALS['user'] = $old_user;

foreach ($made as $f) { @unlink($f); }
foreach (array_reverse($made_dirs) as $d) { @rmdir($d); }
$left = 0;
foreach ($made as $f) { if (file_exists($f)) $left++; }
t_eq($left, 0, 'made-up files removed');

t_done();
