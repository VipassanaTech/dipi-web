<?php
// Referral photos: the referral lists (staff + AT Portal) show the photo through referral-photo/<referral id>, which reads
// it from the server's private folder or else from S3 (where finalized student photos live), only for someone who can see
// that referral on a list. Before, the lists linked /system/files/..., which never existed for these photos (always 404).
// Run from the Drupal root: php7.4 sites/all/modules/dh_manageapp/tests/test-referral-photo.php
// Made-up students, referrals and users inside a rolled-back transaction; made-up photo files are removed at the end.
require __DIR__ . '/lib.php';

echo "Referral photos\n";

$made = array();
$made_dirs = array();

function rp_jpeg() {
  $im = imagecreatetruecolor(4, 4);
  ob_start(); imagejpeg($im); $b = ob_get_clean();
  imagedestroy($im);
  return $b;
}
function rp_put($uri, $bytes, &$made, &$made_dirs) {
  $dir = drupal_dirname($uri);
  $parts = array();
  $d = $dir;
  while (!is_dir($d)) { $parts[] = $d; $d = drupal_dirname($d); }
  foreach (array_reverse($parts) as $p) { drupal_mkdir($p); $made_dirs[] = $p; }
  file_put_contents($uri, $bytes);
  $made[] = $uri;
}
function rp_user($uid, $name, $role_names) {
  $roles = array(DRUPAL_AUTHENTICATED_RID => 'authenticated user');
  foreach ($role_names as $rn) {
    $rid = db_query("select rid from role where name = :n", array(':n' => $rn))->fetchField();
    if (!$rid) { t_ok(FALSE, "role '$rn' exists locally"); continue; }
    $roles[$rid] = $rn;
  }
  return (object) array('uid' => $uid, 'name' => $name, 'roles' => $roles);
}
function rp_map($uid, $centre) {
  db_insert('dh_user_center')->fields(array('uc_user' => $uid, 'uc_center' => $centre, 'uc_deleted' => 0,
    'uc_created_by' => 0, 'uc_updated' => date('Y-m-d H:i:s'), 'uc_updated_by' => 0))->execute();
}
function rp_referral($over) {
  $row = db_query("select * from dh_referral order by r_id desc limit 1")->fetchAssoc();
  unset($row['r_id']);
  $row = array_merge($row, array('r_f_name' => 'Zzqtest', 'r_l_name' => 'Photo', 'r_student' => 0, 'r_photo' => '', 'r_teacher' => 0,
    'r_deleted' => 0, 'r_start' => date('Y-m-d', strtotime('-10 days')), 'r_end' => date('Y-m-d', strtotime('+300 days')),
    'r_created_by' => 0, 'r_updated_by' => 0), $over);
  return (int) db_insert('dh_referral')->fields($row)->execute();
}
function rp_can($account, $id) {
  $GLOBALS['user'] = $account;
  drupal_static_reset('user_access');
  drupal_static_reset('dh_referral_my_at_id');
  return dh_referral_photo_access($id);
}

$jpeg = rp_jpeg();
$tag = 'zzqtest-' . getmypid();
$p_student = "private://final/photo-id/302/999999999/$tag-s.jpg";   // a finalized student photo (S3 on prod)
$p_ref = "private://photo-id/302/999999999/$tag-r.jpg";            // a photo the referral took from an application

t_in_txn(function () use ($jpeg, $p_student, $p_ref, &$made, &$made_dirs) {
  $other = (int) db_query("select c_id from dh_center where c_id not in (0, 302) order by c_id limit 1")->fetchField();
  $ats = db_query("select t_id, concat(t_code, '.', t_gender) as login from dh_teacher where t_status = 'Active' and t_code <> '' order by t_id limit 2")->fetchAll();
  t_ok(count($ats) == 2 && $other > 0, 'setup: two Active teachers and a second centre');

  $sid = t_make_student(array('s_photo' => $p_student));
  $r_centre = rp_referral(array('r_center' => 302, 'r_student' => $sid));                         // centre 302's list
  $r_global = rp_referral(array('r_center' => 0, 'r_teacher' => $ats[0]->t_id, 'r_photo' => $p_ref)); // main list + AT 1's list
  $r_gone = rp_referral(array('r_center' => 0, 'r_teacher' => $ats[0]->t_id, 'r_photo' => $p_ref, 'r_deleted' => 1)); // AT 1's Deleted tab only
  $r_none = rp_referral(array('r_center' => 302));                                                  // no photo
  rp_put($p_student, $jpeg, $made, $made_dirs);
  rp_put($p_ref, $jpeg, $made, $made_dirs);

  $staff302 = rp_user(990001, 'zzqtest990001', array('Centre Admin'));
  rp_map(990001, 302);
  $staff_other = rp_user(990002, 'zzqtest990002', array('Centre Admin'));
  rp_map(990002, $other);
  $ref_admin = rp_user(990003, 'zzqtest990003', array('Referral Admin'));
  $at1 = rp_user(990004, $ats[0]->login, array('AT Portal'));
  $at2 = rp_user(990005, $ats[1]->login, array('AT Portal'));
  $anon = drupal_anonymous_user();

  echo "Who may see a referral's photo\n";
  t_ok(rp_can($staff302, $r_centre) === TRUE, "centre staff: own centre's referral");
  t_ok(rp_can($staff_other, $r_centre) === FALSE, "staff of another centre: refused");
  t_ok(rp_can($ref_admin, $r_centre) === FALSE, 'main-list user without the centre: refused for a centre referral');
  t_ok(rp_can($ref_admin, $r_global) === TRUE, 'main-list user: an active main-list referral');
  t_ok(rp_can($ref_admin, $r_gone) === FALSE, 'main-list user: a deleted referral (the main list does not show it)');
  t_ok(rp_can($at1, $r_gone) === TRUE, "AT: own deleted referral (AT Portal Deleted tab)");
  t_ok(rp_can($at2, $r_gone) === FALSE, "another AT: refused");
  t_ok(rp_can($at1, $r_centre) === FALSE, 'AT: a centre referral is refused');
  t_ok(rp_can($anon, $r_global) === FALSE, 'not logged in: refused');
  foreach (array('abc', "$r_global or 1=1", '1e3', '999999999', '') as $bad)
    t_ok(rp_can($staff302, $bad) === FALSE, "bad id '$bad': refused");

  echo "Which photo, and reading it\n";
  t_eq(dh_referral_photo_uri($r_centre), $p_student, 'linked student: the student photo');
  t_eq(dh_referral_photo_uri($r_global), $p_ref, "no student: the referral's own photo");
  t_eq(dh_referral_photo_uri($r_none), '', 'no photo: empty');
  t_eq(dh_referral_photo_bytes($p_student), $jpeg, 'a photo on the server disk is read from there');
  $asked = array();
  $fake_s3 = function ($bucket, $key, $type) use ($jpeg, &$asked) { $asked[] = array($key, $type); return array('success' => TRUE, 'data' => $jpeg); };
  $missing = "private://final/photo-id/302/999999999/zzqtest-not-on-disk.jpg";
  t_eq(dh_referral_photo_bytes($missing, $fake_s3), $jpeg, 'not on disk: read from S3');
  t_eq($asked, array(array('final/photo-id/302/999999999/zzqtest-not-on-disk.jpg', 'stream')), 'S3 is asked for the key without private://');
  $not_image = function ($bucket, $key, $type) { return array('success' => TRUE, 'data' => '<html>zzq</html>'); };
  t_eq(dh_referral_photo_bytes($missing, $not_image), '', 'S3 answer that is not a picture: nothing is sent');
  $s3_fail = function ($bucket, $key, $type) { return array('success' => FALSE, 'data' => NULL, 'message' => 'zzq'); };
  t_eq(dh_referral_photo_bytes($missing, $s3_fail), '', 'S3 failure: nothing is sent');
  t_eq(dh_referral_photo_bytes('public://zzq.jpg'), '', 'only private photos');

  echo "The lists' photo link\n";
  $u = dh_referral_photo_url(array('r_id' => $r_centre, 's_photo' => $p_student));
  t_ok(strpos($u, '/referral-photo/' . $r_centre . '?v=') !== FALSE, 'the list links referral-photo/<id>');
  t_ok(strpos($u, 'system/files') === FALSE, 'never /system/files');
  t_eq(dh_referral_photo_url(array('r_id' => $r_none, 's_photo' => '')), '', 'no photo: no link');
  t_ok($u !== dh_referral_photo_url(array('r_id' => $r_centre, 's_photo' => $p_ref)), 'a new photo gets a new link (no old copy in the browser)');

  echo "AT Portal list: the AT is found by login name\n";
  $GLOBALS['user'] = $at1; drupal_static_reset('dh_referral_my_at_id');
  t_eq(dh_referral_my_at_id(), (int) $ats[0]->t_id, 'the AT of this login');
  $GLOBALS['user'] = rp_user(990006, "x' or '1'='1", array('AT Portal')); drupal_static_reset('dh_referral_my_at_id');
  t_eq(dh_referral_my_at_id(), 0, 'a login name with quote marks finds no AT');
});

$items = dh_manageapp_menu();
t_ok(isset($items['referral-photo/%']) && $items['referral-photo/%']['access callback'] == 'dh_referral_photo_access', 'route referral-photo/% with its access check');
$src = file_get_contents(__DIR__ . '/../inc/referral.inc') . file_get_contents(__DIR__ . '/../../dh_atportal/dh_atportal.module');
t_ok(strpos($src, "file_create_url(\$r['s_photo'])") === FALSE, 'no list links photos through /system/files any more');
$f = new ReflectionFunction('my_referral');
$body = implode('', array_slice(file(__DIR__ . '/../../dh_atportal/dh_atportal.module'), $f->getStartLine() - 1, $f->getEndLine() - $f->getStartLine() + 1));
t_ok(strpos($body, "'\$user->name'") === FALSE && strpos($body, 'dh_referral_my_at_id()') !== FALSE, 'AT Portal My Referrals: login name no longer pasted into the query');

foreach (array_reverse($made) as $f) @unlink($f);
foreach (array_reverse($made_dirs) as $d) @rmdir($d);
t_ok(!file_exists($p_student) && !file_exists($p_ref), 'made-up photo files removed');
t_done();
