<?php
// Passing an LC review to another teacher FROM THE EMAIL REVIEW LINK (29 Nov 2026), with the same steps as the AT Portal:
// one shared DIPI function (inc/lc-transfer.inc) does the change, the Activity Log line, the review email to the new
// teacher (new link code: the old teacher's link stops working) and the student's letter. The email page
// (applicant site review-lc.php) calls it through lc-transfer-trigger.php -> dh_lc_transfer_cli().
// Teacher lists = the AT Portal's: Recommending AT = Active teachers with an email; Area AT = Active CAT / Full-T / LC Area
// teachers (CAT only for a 60-day course); never the present teacher. The email link may act only on its own open step.
// Every action runs in its own PHP process with letters RECORDED instead of sent ($GLOBALS['dh_letter_capture']), on a
// made-up centre with a copy of the template's (centre 0) letters, made-up teachers and applicants; all deleted at the end.
// Run: php7.4 sites/all/modules/dh_manageapp/tests/test-lc-email-transfer.php
require __DIR__ . '/lib.php';

$LC = 13;      // 45-DayOSC
$LC60 = 14;    // 60-DayOSC
$runner = tempnam(sys_get_temp_dir(), 'zzq-email-transfer-');
file_put_contents($runner, '<?php
define("DRUPAL_ROOT", getcwd()); $_SERVER["REMOTE_ADDR"] = "127.0.0.1"; $_SERVER["HTTP_HOST"] = "localhost"; $_SERVER["SCRIPT_NAME"] = "/index.php";
require_once DRUPAL_ROOT . "/includes/bootstrap.inc"; drupal_bootstrap(DRUPAL_BOOTSTRAP_FULL);
if (stripos(db_query("select @@hostname")->fetchField(), "vri") !== FALSE) exit("refusing\n");
$GLOBALS["conf"]["mailgun_key"] = "zzq-no-mail"; $GLOBALS["conf"]["mode_test_emails"] = "";
$GLOBALS["dh_letter_capture"] = array();
register_shutdown_function(function () { echo "\nCAPTURE:" . json_encode($GLOBALS["dh_letter_capture"]) . "\n"; });
$in = json_decode($argv[1], TRUE);
switch ($in["do"]) {
  case "email": $r = dh_lc_transfer_cli($in["args"]); echo "RESULT:" . json_encode($r) . "\n"; break;
  case "portal": $GLOBALS["user"] = user_load(1); $GLOBALS["user"]->name = $in["name"]; $_GET["q"] = "lc-review/app/" . (int) $in["app"];
    $form = array(); $fs = array("input" => $in["req"]); dh_atportal_review_form_validate($form, $fs);
    if ($e = form_get_errors()) { echo "ERRORS:" . implode(" | ", $e) . "\n"; break; }
    try { dh_atportal_review_form_submit($form, $fs); } catch (Exception $x) { if (get_class($x) != "DrupalGotoException") echo "EXC:" . $x->getMessage() . "\n"; }
    break;
}
');
$made = array('centre' => 0, 'course' => array(), 'app' => array(), 'teacher' => array(), 'letter' => array(), 'field' => array());
$max = function ($t, $col) { return (int) db_query("select coalesce(max($col), 0) from $t")->fetchField(); };
$start = array('dh_tag' => $max('dh_tag', 't_id'), 'dh_log' => $max('dh_log', 'l_id'));
$uids = db_query("select td_key, td_val1 from dh_type_detail where td_type = 'COURSE-APPLICANT'")->fetchAllKeyed();
try {
  foreach (array('Recommending AT Changed', 'Area AT Changed') as $n)
    if (!dh_letter_by_name(0, $n)) throw new Exception("centre 0 has no '$n' letter: run deploy/2026-11-21-lc-teacher-change-letters.php --apply first");
  $teacher = function ($code, $g, $last, $flags = array(), $email = TRUE) use (&$made) {
    $made['teacher'][] = db_insert('dh_teacher')->fields(array_merge(array('t_code' => $code, 't_gender' => $g, 't_f_name' => 'Zzq', 't_l_name' => $last, 't_status' => 'Active',
      't_email' => $email ? 'zzqtest-' . strtolower($last) . '@example.invalid' : '', 't_created_by' => 0, 't_updated_by' => 0), $flags))->execute();
  };
  $teacher('ZZQ9', 'M', 'Recoteacher'); $teacher('ZZQ7', 'M', 'Othereco'); $teacher('ZZQ6', 'M', 'Noemail', array(), FALSE);
  $teacher('ZZQ8', 'F', 'Areateacher', array('t_full_t' => 1)); $teacher('ZZQ5', 'F', 'Otherarea', array('t_full_t' => 1));
  $teacher('ZZQ4', 'F', 'Notarea'); $teacher('ZZQ3', 'M', 'Catteacher', array('t_cat' => 1));
  $teacher('ZZQ2', 'M', 'Leftteacher', array('t_full_t' => 1, 't_status' => 'Inactive'));
  // made-up centre (no emails) with a copy of the template's letters and letter fields
  $c = db_query("select * from dh_center where c_id > 0 order by c_id desc limit 1")->fetchAssoc();
  unset($c['c_id']);
  $made['centre'] = $cen = (int) db_insert('dh_center')->fields(array_merge($c, array('c_name' => 'Zzqtest Centre ' . mt_rand(100000, 999999), 'c_email' => '', 'c_lc_admin_email' => '')))->execute();
  foreach (db_query("select * from dh_letter where l_center = 0 and l_deleted = 0")->fetchAll(PDO::FETCH_ASSOC) as $l) {
    unset($l['l_id']); $l['l_center'] = $cen; $l['l_created'] = $l['l_updated'] = date('Y-m-d H:i:s');
    $made['letter'][] = db_insert('dh_letter')->fields($l)->execute();
  }
  foreach (db_query("select * from dh_letter_fields where lf_center = 0 and lf_deleted = 0")->fetchAll(PDO::FETCH_ASSOC) as $f) {
    unset($f['lf_id']); $f['lf_center'] = $cen;
    $made['field'][] = db_insert('dh_letter_fields')->fields($f)->execute();
  }
  $lid = function ($name) use ($cen) { return dh_letter_by_name($cen, $name); };
  $course = function ($type, $start_days) use ($cen, &$made) {
    return $made['course'][] = t_make_course(array('c_center' => $cen, 'c_course_type' => $type, 'c_start' => date('Y-m-d', strtotime("$start_days days")),
      'c_end' => date('Y-m-d', strtotime(($start_days + 45) . ' days')), 'c_processed' => 0, 'c_finalize_mail' => 0));
  };
  $lc = $course($LC, 20); $lc60 = $course($LC60, 20); $started = $course($LC, -3);
  $new = function ($status, $reco_at, $reco, $area_at, $area, $in = NULL) use (&$lc, &$made) {
    $id = t_make_applicant($in ? $in : $lc, array('a_attended' => 0, 'a_status' => $status, 'a_email' => 'zzqtest-et@example.invalid', 'a_updated_by' => 0));
    db_delete('dh_applicant_attended')->condition('aa_applicant', $id)->execute();
    db_insert('dh_applicant_lc')->fields(array('al_applicant' => $id, 'al_recommending' => $reco_at, 'al_recommending_approved' => $reco, 'al_area_at' => $area_at,
      'al_area_at_approved' => $area, 'al_recommending_auth' => 'zzqOLDreco' . $id, 'al_area_auth' => 'zzqOLDarea' . $id))->execute();
    $made['app'][] = $id;
    return $id;
  };
  $run = function ($in) use ($runner) {
    $out = (string) shell_exec('php7.4 ' . escapeshellarg($runner) . ' ' . escapeshellarg(json_encode($in)) . ' 2>&1');
    $res = preg_match('/RESULT:(.*)/', $out, $m) ? json_decode($m[1], TRUE) : NULL;
    $err = preg_match('/ERRORS:(.*)/', $out, $m) ? trim($m[1]) : '';
    $cap = preg_match('/CAPTURE:(.*)/', $out, $m) ? json_decode($m[1], TRUE) : NULL;
    return array('res' => $res, 'err' => $err, 'cap' => $cap, 'raw' => substr($out, 0, 400));
  };
  // what the email page passes: script, application id, step, new teacher and comment base64-encoded (any language
  // survives the shell)
  $email = function ($id, $kind, $to, $comment = '') use ($run) {
    return $run(array('do' => 'email', 'args' => array('lc-transfer-trigger.php', (string) $id, $kind, base64_encode($to), base64_encode($comment))));
  };
  $sent = function ($cap) { return is_array($cap) ? array_map(function ($c) { return $c['type'] . ':' . ($c['letter_id'] ? $c['letter_id'] : $c['event']); }, $cap) : 'no capture'; };
  $row = function ($id) {
    return db_query("select a.a_status, a.a_updated_by, al.al_recommending, al.al_recommending_approved r, al.al_area_at, al.al_area_at_approved ar, al.al_recommending_auth ra, al.al_area_auth aa
      from dh_applicant a join dh_applicant_lc al on al.al_applicant = a.a_id where a.a_id = :a", array(':a' => $id))->fetchAssoc();
  };
  $logs = function ($id, $like) use ($start) {
    return db_query("select l_user, l_msg from dh_log where l_id > :l and l_identifier = :a and l_msg like :m order by l_id", array(':l' => $start['dh_log'], ':a' => (string) $id, ':m' => $like))->fetchAll(PDO::FETCH_ASSOC);
  };
  $res = function ($r) { return is_array($r['res']) ? array((int) $r['res']['code'], json_decode($r['res']['out'], TRUE)) : array(-1, $r['raw']); };

  // --- Recommending AT link: Transfer to another Recommending AT
  $a1 = $new('R-ATReview', 'Zzq Recoteacher', 'Pending', '', 'Pending');
  $r = $email($a1, 'reco', 'Zzq Othereco', 'Knows the student better');
  t_eq($res($r), array(0, array('ok' => TRUE, 'msg' => 'Sent to Zzq Othereco for the Recommending AT review.')), 'E1 reco transfer from the email link: done');
  $x = $row($a1);
  t_eq(array($x['a_status'], $x['al_recommending'], $x['r'], $x['al_area_at'], $x['ar']), array('R-ATReview', 'Zzq Othereco', 'Pending', '', 'Pending'),
    'E2 ... new Recommending AT; step still Pending; still R-ATReview');
  t_ok($x['ra'] !== 'zzqOLDreco' . $a1, 'E3 ... the old teacher\'s review link code is gone (their link stops working)');
  t_eq((int) $x['a_updated_by'], (int) $uids['COURSE-R-AT-UID'], 'E4 ... saved as the "Reco-AT" system user, like the other email-link decisions');
  t_eq(array_map(function ($l) { return array((int) $l['l_user'], $l['l_msg']); }, $logs($a1, 'RecoAT Transfer from %')),
    array(array((int) $uids['COURSE-R-AT-UID'], 'RecoAT Transfer from Zzq Recoteacher to Zzq Othereco (Comment: Knows the student better) (by email link)')),
    'E5 ... Activity Log: who to whom, the comment, and that it came from the email link');
  t_eq($sent($r['cap']), array('r-teacher:' . $lid('Recommending Review'), 'applicant:' . $lid('Recommending AT Changed')),
    'E6 ... review request to the new teacher, then "Recommending AT Changed" to the student');

  $a2 = $new('R-ATReview', 'Zzq Recoteacher', 'Pending', '', 'Pending');
  $before = $row($a2);
  foreach (array(
      array('E7 to the present Recommending AT', 'Zzq Recoteacher', 'Zzq Recoteacher is already the Recommending AT. Please choose another teacher.'),
      array('E8 to a teacher with no email in DIPI', 'Zzq Noemail', 'Please choose a teacher from the list.'),
      array('E9 to a name that is not an Active teacher', 'Zzq Leftteacher', 'Please choose a teacher from the list.'),
      array('E10 with no teacher chosen', '', 'Please choose a teacher from the list.'),
    ) as $case) {
    $r = $email($a2, 'reco', $case[1]);
    t_eq($res($r), array(1, array('ok' => FALSE, 'msg' => $case[2])), $case[0] . ': refused');
  }
  t_eq($row($a2), $before, 'E11 ... nothing changed');
  t_eq(count($logs($a2, '%Transfer%')), 0, 'E12 ... nothing logged');
  t_eq($sent($r['cap']), array(), 'E13 ... no letter sent');

  // the email link may act only on its own open step
  $a3 = $new('A-ATReview', 'Zzq Recoteacher', 'Approved', 'Zzq Areateacher', 'Pending');
  t_eq($res($email($a3, 'reco', 'Zzq Othereco')), array(1, array('ok' => FALSE, 'msg' => 'This review step is already decided, so nothing was changed.')),
    'E14 reco transfer after the Recommending AT approved: refused');
  t_eq($row($a3)['al_recommending'], 'Zzq Recoteacher', 'E15 ... nothing changed');
  $a4 = $new('R-ATReview', 'Zzq Recoteacher', 'Pending', '', 'Pending', $started);
  t_eq($res($email($a4, 'reco', 'Zzq Othereco')), array(1, array('ok' => FALSE, 'msg' => 'The course has already started, so nothing was changed.')),
    'E16 course already started: refused');
  $a5 = $new('Errors', 'Zzq Recoteacher', 'Pending', '', 'Pending');
  t_eq($res($email($a5, 'reco', 'Zzq Othereco'))[0], 0, 'E17 status "Errors" with the Recommending AT step still open: allowed (as for the other email-link actions)');

  // --- Area AT link: Transfer to another Area AT
  $a6 = $new('A-ATReview', 'Zzq Recoteacher', 'Approved', 'Zzq Areateacher', 'Pending');
  $r = $email($a6, 'area', 'Zzq Otherarea', 'On leave');
  t_eq($res($r), array(0, array('ok' => TRUE, 'msg' => 'Sent to Zzq Otherarea for the Area AT review.')), 'E18 area transfer from the email link: done');
  $x = $row($a6);
  t_eq(array($x['a_status'], $x['r'], $x['al_area_at'], $x['ar'], $x['al_recommending']), array('A-ATReview', 'Approved', 'Zzq Otherarea', 'Pending', 'Zzq Recoteacher'),
    'E19 ... new Area AT; area step still Pending; still A-ATReview');
  t_ok($x['aa'] !== 'zzqOLDarea' . $a6, 'E20 ... the old Area AT\'s review link code is gone');
  t_eq((int) $x['a_updated_by'], (int) $uids['COURSE-A-AT-UID'], 'E21 ... saved as the "Area-T" system user');
  t_eq(array_map(function ($l) { return array((int) $l['l_user'], $l['l_msg']); }, $logs($a6, 'AreaT Transfer %')),
    array(array((int) $uids['COURSE-A-AT-UID'], 'AreaT Transfer from Zzq Areateacher to Zzq Otherarea (Comment: On leave) (by email link)')), 'E22 ... Activity Log line');
  t_eq($sent($r['cap']), array('a-teacher:' . $lid('Area Teacher Review'), 'applicant:' . $lid('Area AT Changed')),
    'E23 ... review request to the new Area AT, then "Area AT Changed" to the student');

  $a7 = $new('A-ATReview', 'Zzq Recoteacher', 'Approved', 'Zzq Areateacher', 'Pending');
  t_eq($res($email($a7, 'area', 'Zzq Areateacher')), array(1, array('ok' => FALSE, 'msg' => 'Zzq Areateacher is already the Area AT. Please choose another teacher.')),
    'E24 to the present Area AT: refused');
  t_eq($res($email($a7, 'area', 'Zzq Notarea')), array(1, array('ok' => FALSE, 'msg' => 'Please choose a teacher from the list.')),
    'E25 to an Active teacher who is not CAT / Full-T / LC Area: refused');
  t_eq($res($email($a7, 'area', 'Zzq Catteacher'))[0], 0, 'E26 to a CAT: allowed');
  $a8 = $new('A-ATReview', 'Zzq Recoteacher', 'Approved', 'Zzq Catteacher', 'Pending', $lc60);
  t_eq($res($email($a8, 'area', 'Zzq Otherarea')), array(1, array('ok' => FALSE, 'msg' => 'Please choose a teacher from the list.')),
    'E27 60-day course: a Full-T is not in the list (CAT only): refused');
  $a9 = $new('R-ATReview', 'Zzq Recoteacher', 'Pending', '', 'Pending');
  t_eq($res($email($a9, 'area', 'Zzq Otherarea')), array(1, array('ok' => FALSE, 'msg' => 'This review step is not open yet, so nothing was changed.')),
    'E28 area transfer while the Recommending AT has not decided: refused');
  t_eq($row($a9)['al_area_at'], '', 'E29 ... nothing changed');

  // bad input to the command-line entry
  foreach (array(
      array('E30 no application id', array('lc-transfer-trigger.php'), 'Usage: lc-transfer-trigger.php <application-id> reco|area <new teacher, base64> [comment, base64] | <application-id> back <reason, base64>'),
      array('E31 an id that is not a number', array('lc-transfer-trigger.php', '12x', 'reco', base64_encode('Zzq Othereco')), 'The application id must be a number.'),
      array('E32 an unknown step', array('lc-transfer-trigger.php', (string) $a2, 'both', base64_encode('Zzq Othereco')), 'The step must be reco, area or back.'),
      array('E33 an application that does not exist', array('lc-transfer-trigger.php', '999999999', 'reco', base64_encode('Zzq Othereco')), 'This application was not found.'),
      array('E33b a teacher name that is not base64', array('lc-transfer-trigger.php', (string) $a2, 'reco', 'Zzq Othereco!'), 'The teacher name could not be read.'),
      array('E33c a comment that is not base64', array('lc-transfer-trigger.php', (string) $a2, 'reco', base64_encode('Zzq Othereco'), 'not base64!'), 'The comment could not be read.'),
    ) as $case) {
    $r = $run(array('do' => 'email', 'args' => $case[1]));
    t_eq($res($r), array(1, array('ok' => FALSE, 'msg' => $case[2])), $case[0] . ': refused');
  }
  // the real script file (no side effects: bad input only)
  $out = (string) shell_exec('cd ' . escapeshellarg(DRUPAL_ROOT) . ' && php7.4 lc-transfer-trigger.php 12x reco "Zzq Othereco" 2>&1; echo "EXIT:$?"');
  t_eq(trim($out), '{"ok":false,"msg":"The application id must be a number."}' . "\nEXIT:1", 'E34 lc-transfer-trigger.php itself: one JSON line, exit code 1');
  // a comment in Hindi reaches the Activity Log unchanged
  $a12 = $new('R-ATReview', 'Zzq Recoteacher', 'Pending', '', 'Pending');
  t_eq($res($email($a12, 'reco', 'Zzq Othereco', 'वे इस विद्यार्थी को जानते हैं'))[0], 0, 'E35 reco transfer with a Hindi comment: done');
  t_eq(array_column($logs($a12, 'RecoAT Transfer from %'), 'l_msg'), array('RecoAT Transfer from Zzq Recoteacher to Zzq Othereco (Comment: वे इस विद्यार्थी को जानते हैं) (by email link)'),
    'E36 ... the comment is logged unchanged');

  // --- AT Portal uses the same steps (shared function)
  $a10 = $new('A-ATReview', 'Zzq Recoteacher', 'Approved', 'Zzq Areateacher', 'Pending');
  $r = $run(array('do' => 'portal', 'app' => $a10, 'name' => 'zzq8.f', 'req' => array('action' => 'Transfer', 'transfer_area_teacher' => 'Zzq Otherarea', 'comments' => 'Busy')));
  t_eq($r['err'], '', 'P1 AT Portal area transfer: saved');
  t_eq(array_column($logs($a10, 'AreaT Transfer %'), 'l_msg'), array('AreaT Transfer from Zzq Areateacher to Zzq Otherarea (Comment: Busy)'), 'P2 ... same log line as the email link (without "by email link")');
  t_eq($sent($r['cap']), array('a-teacher:' . $lid('Area Teacher Review'), 'applicant:' . $lid('Area AT Changed')), 'P3 ... same letters as the email link');
  t_eq($row($a10)['a_status'], 'A-ATReview', 'P4 ... still A-ATReview');
  $a11 = $new('R-ATReview', 'Zzq Recoteacher', 'Pending', '', 'Pending');
  $r = $run(array('do' => 'portal', 'app' => $a11, 'name' => 'zzq9.m', 'req' => array('action' => 'TransferReco', 'transfer_reco_teacher' => 'Zzq Othereco', 'comments' => '', 'area_teacher' => '')));
  t_eq(array($r['err'], array_column($logs($a11, 'RecoAT Transfer %'), 'l_msg'), $sent($r['cap'])),
    array('', array('RecoAT Transfer from Zzq Recoteacher to Zzq Othereco'), array('r-teacher:' . $lid('Recommending Review'), 'applicant:' . $lid('Recommending AT Changed'))),
    'P5 AT Portal reco transfer: same log line and letters as before');
}
finally {
  if ($made['app']) {
    foreach (array('dh_applicant_attended' => 'aa_applicant', 'dh_applicant_lc' => 'al_applicant', 'dh_applicant_course' => 'ac_applicant', 'dh_application_tag' => 'at_application',
        'dh_application_tag_log' => 'atl_application', 'dh_applicant' => 'a_id') as $t => $col)
      db_delete($t)->condition($col, $made['app'], 'IN')->execute();
    db_query("delete from dh_log where l_id > :l and l_identifier in (:a)", array(':l' => $start['dh_log'], ':a' => array_map('strval', $made['app'])));
  }
  $newtags = db_query("select t_id from dh_tag where t_id > :t", array(':t' => $start['dh_tag']))->fetchCol();
  if ($newtags) {
    db_delete('dh_tag_log')->condition('tl_tag', $newtags, 'IN')->execute();
    db_delete('dh_tag')->condition('t_id', $newtags, 'IN')->execute();
  }
  foreach ($made['course'] as $c) { db_delete('dh_course')->condition('c_id', $c)->execute(); db_delete('dh_course_log')->condition('crl_course', $c)->execute(); }
  if ($made['letter']) db_delete('dh_letter')->condition('l_id', $made['letter'], 'IN')->execute();
  if ($made['field']) db_delete('dh_letter_fields')->condition('lf_id', $made['field'], 'IN')->execute();
  if ($made['centre']) { db_delete('dh_center')->condition('c_id', $made['centre'])->execute(); db_query("delete from dh_log where l_id > :l and l_center = :c", array(':l' => $start['dh_log'], ':c' => $made['centre'])); }
  if ($made['teacher']) {
    db_delete('dh_teacher')->condition('t_id', $made['teacher'], 'IN')->execute();
    db_delete('dh_teacher_log')->condition('tl_teacher', $made['teacher'], 'IN')->execute();
  }
  @unlink($runner);
  echo '  cleanup: ' . count($made['app']) . ' made-up applicants, ' . count($made['teacher']) . " teachers\n";
}
t_ok((int) db_query("select count(*) from dh_applicant where a_email = 'zzqtest-et@example.invalid'")->fetchField() === 0
  && (int) db_query("select count(*) from dh_teacher where t_code like 'ZZQ_'")->fetchField() === 0
  && (int) db_query("select count(*) from dh_center where c_name like 'Zzqtest Centre%'")->fetchField() === 0, 'C1 nothing left behind');
t_done();
