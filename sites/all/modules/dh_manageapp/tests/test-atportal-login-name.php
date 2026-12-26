<?php
// AT Portal pages find the logged-in AT by login name (<teacher code>.<gender>). The login name must go to the database
// as a value, never as part of the query text: Drupal allows a quote mark in a login name, so a name like
// "x' or t_id like '5" used to make the query pick another teacher (and open that teacher's referrals, course
// assignments and LC applications).
// Run from the Drupal root: php7.4 sites/all/modules/dh_manageapp/tests/test-atportal-login-name.php
// Made-up teacher, course, applicant, referral and users inside a rolled-back transaction.
require __DIR__ . '/lib.php';

echo "AT Portal login name sent as a value\n";

// 1. No AT Portal file builds a query from the login name.
$dir = DRUPAL_ROOT . '/sites/all/modules/dh_atportal/';
$bad = array("'\$user->name'", "'\".\$user->name.\"'", "= '\$at_code'", "t_code='\".\$at_code.\"'", "t_gender='\".\$gender.\"'");
foreach (array('dh_atportal.module', 'schedule.inc', 'address-book.inc') as $f) {
  $src = file_get_contents($dir . $f);
  $n = 0;
  foreach ($bad as $b) $n += substr_count($src, $b);
  t_eq($n, 0, "$f: no query text built from the login name");
}
$rf = new ReflectionFunction('atrefid_load');
$body = implode('', array_slice(file($rf->getFileName()), $rf->getStartLine() - 1, $rf->getEndLine() - $rf->getStartLine() + 1));
t_ok(strpos($body, 'r_id=$id') === FALSE && strpos($body, 'r_teacher=$at_id') === FALSE, 'atrefid_load sends the referral and teacher ids as values');

function ln_user($uid, $name) {
  return (object) array('uid' => $uid, 'name' => $name, 'roles' => array(DRUPAL_AUTHENTICATED_RID => 'authenticated user'));
}
function ln_as($account) {
  $GLOBALS['user'] = $account;
  drupal_static_reset('user_access');
}

t_in_txn(function () {
  $tag = mt_rand(1000, 9999);
  $code = 'ZQ' . $tag;
  $row = db_query("select * from dh_teacher where t_status = 'Active' order by t_id desc limit 1")->fetchAssoc();
  unset($row['t_id']);
  $tid = (int) db_insert('dh_teacher')->fields(array_merge($row, array('t_code' => $code, 't_gender' => 'M', 't_status' => 'Active',
    't_f_name' => 'Zzqtest', 't_l_name' => "Teacher$tag", 't_email' => '')))->execute();

  $at = ln_user(99999901, "$code.M");
  $bad_name = "zzq' or t_id like '$tid";
  $attacker = ln_user(99999902, $bad_name);
  t_ok(user_validate_name($bad_name) === NULL, 'Drupal accepts the quote-mark name as a login name');
  ln_as($attacker);
  t_ok(!user_access('access all centres') && !user_access('at portal superadmin') && !user_access('access any profile')
    && !user_access('approve applications on behalf of at'), 'the made-up users have no extra access');

  // Referral given by the made-up teacher (main list).
  $r = db_query("select * from dh_referral order by r_id desc limit 1")->fetchAssoc();
  unset($r['r_id']);
  $rid = (int) db_insert('dh_referral')->fields(array_merge($r, array('r_f_name' => 'Zzqtest', 'r_l_name' => 'Ref', 'r_center' => 0,
    'r_teacher' => $tid, 'r_student' => 0, 'r_deleted' => 0, 'r_photo' => '', 'r_created_by' => 0, 'r_updated_by' => 0)))->execute();
  ln_as($at);       t_eq(atrefid_load($rid), $rid, 'atrefid_load: the AT opens their own referral');
  ln_as($attacker); t_eq(atrefid_load($rid), FALSE, 'atrefid_load: the quote-mark name does not open it');

  // Course assignment of the made-up teacher.
  $course = t_make_course();
  $ct = db_query("select * from dh_course_teacher order by ct_id desc limit 1")->fetchAssoc();
  unset($ct['ct_id']);
  $ctid = (int) db_insert('dh_course_teacher')->fields(array_merge($ct, array('ct_course' => $course, 'ct_teacher' => $tid)))->execute();
  ln_as($at);       t_eq(atappid_load($ctid), $ctid, 'atappid_load: the AT opens their own course assignment');
  ln_as($attacker); t_eq(atappid_load($ctid), FALSE, 'atappid_load: the quote-mark name does not open it');

  // LC application recommended by the made-up teacher.
  $aid = t_make_applicant($course);
  db_insert('dh_applicant_lc')->fields(array('al_applicant' => $aid, 'al_recommending' => "Zzqtest Teacher$tag"))->execute();
  ln_as($at);       t_eq(lcappid_load($aid), $aid, 'lcappid_load: the AT opens an LC application they recommend');
  ln_as($attacker); t_eq(lcappid_load($aid), FALSE, 'lcappid_load: the quote-mark name does not open it');
});

t_done();
