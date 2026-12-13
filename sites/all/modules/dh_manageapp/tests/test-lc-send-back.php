<?php
// The Area AT sends a long-course application back to the Recommending AT with a reason (owner, 12 Dec 2026): one shared
// DIPI step (dh_lc_send_back, inc/lc-transfer.inc) used by the AT Portal, the email review link (lc-transfer-trigger.php
// "back") and the centre's search page (Change Status "Send back to R-AT", on behalf of the Area AT).
//   - back to R-ATReview, Recommending step Pending again, the Area AT cleared (the Recommending AT chooses one again, so
//     the old Area AT's link stops working and the review leaves their lists);
//   - the reason is saved as the Area AT comment: Sent back by Area AT "X": reason (someone else: by user "u" on behalf of);
//   - the Recommending AT gets the usual review email; the student gets "Area AT Sent Back" (both names, never the reason);
//   - a Recommending AT without an email: R-ATTransfer as for any review email that cannot go, no "sent back" letter.
// Every action runs in its own PHP process with letters RECORDED instead of sent, on a made-up centre with a copy of the
// template's letters, made-up teachers and applicants; all deleted at the end.
// Needs the "Area AT Sent Back" letter in the template: deploy/2026-12-12-lc-sent-back-letter.php --apply.
// Run: php7.4 sites/all/modules/dh_manageapp/tests/test-lc-send-back.php
require __DIR__ . '/lib.php';

$LC = 13;      // 45-DayOSC
$runner = tempnam(sys_get_temp_dir(), 'zzq-send-back-');
file_put_contents($runner, '<?php
define("DRUPAL_ROOT", getcwd()); $_SERVER["REMOTE_ADDR"] = "127.0.0.1"; $_SERVER["HTTP_HOST"] = "localhost"; $_SERVER["SCRIPT_NAME"] = "/index.php";
require_once DRUPAL_ROOT . "/includes/bootstrap.inc"; drupal_bootstrap(DRUPAL_BOOTSTRAP_FULL);
if (stripos(db_query("select @@hostname")->fetchField(), "vri") !== FALSE) exit("refusing\n");
$GLOBALS["conf"]["mailgun_key"] = "zzq-no-mail"; $GLOBALS["conf"]["mode_test_emails"] = ""; $GLOBALS["conf"]["s3_bucket_name"] = "";
$GLOBALS["dh_letter_capture"] = array();
register_shutdown_function(function () { echo "\nCAPTURE:" . json_encode($GLOBALS["dh_letter_capture"]) . "\n"; });
$in = json_decode($argv[1], TRUE);
if (isset($in["name"])) { $GLOBALS["user"] = user_load(1); $GLOBALS["user"]->name = $in["name"]; }
switch ($in["do"]) {
  case "email": $r = dh_lc_transfer_cli($in["args"]); echo "RESULT:" . json_encode($r) . "\n"; break;
  case "form": $_GET["q"] = "lc-review/app/" . (int) $in["app"]; $f = drupal_get_form("dh_atportal_review_form", (int) $in["app"]);
    echo "RESULT:" . json_encode(isset($f["action"]["#options"]) ? array_keys($f["action"]["#options"]) : NULL) . "\n"; break;
  case "portal": $_GET["q"] = "lc-review/app/" . (int) $in["app"];
    $form = array(); $fs = array("input" => $in["req"]); dh_atportal_review_form_validate($form, $fs);
    if ($e = form_get_errors()) { echo "ERRORS:" . implode(" | ", $e) . "\n"; break; }
    try { dh_atportal_review_form_submit($form, $fs); } catch (Exception $x) { if (get_class($x) != "DrupalGotoException") echo "EXC:" . $x->getMessage() . "\n"; }
    echo "RESULT:" . json_encode(drupal_get_messages()) . "\n"; break;
  case "search": $_GET["q"] = "change-status/" . (int) $in["app"]; $_REQUEST = $_GET = array_merge(array("q" => $_GET["q"]), $in["req"]); _change_status(); break;
}
');
$made = array('centre' => 0, 'course' => array(), 'app' => array(), 'teacher' => array(), 'letter' => array(), 'field' => array(), 'lcadmin' => array());
$max = function ($t, $col) { return (int) db_query("select coalesce(max($col), 0) from $t")->fetchField(); };
$start = array('dh_tag' => $max('dh_tag', 't_id'), 'dh_log' => $max('dh_log', 'l_id'));
$uids = db_query("select td_key, td_val1 from dh_type_detail where td_type = 'COURSE-APPLICANT'")->fetchAllKeyed();
$me = user_load(1)->name;
try {
  foreach (array('Area AT Sent Back', 'Recommending AT Returned') as $n)
    if (!dh_letter_by_name(0, $n)) throw new Exception("centre 0 has no '$n' letter: run deploy/2026-12-12-lc-sent-back-letter.php --apply first");
  $teacher = function ($code, $g, $last, $flags = array(), $email = TRUE) use (&$made) {
    return $made['teacher'][] = db_insert('dh_teacher')->fields(array_merge(array('t_code' => $code, 't_gender' => $g, 't_f_name' => 'Zzq', 't_l_name' => $last, 't_status' => 'Active',
      't_email' => $email ? 'zzqtest-' . strtolower($last) . '@example.invalid' : '', 't_created_by' => 0, 't_updated_by' => 0), $flags))->execute();
  };
  $teacher('ZQB9', 'M', 'Sbreco'); $teacher('ZQB6', 'M', 'Sbnoemail', array(), FALSE);
  $area_tid = $teacher('ZQB8', 'F', 'Sbarea', array('t_full_t' => 1)); $teacher('ZQB5', 'F', 'Sbother', array('t_full_t' => 1));
  // uid 1, named "zzqsbadmin" below, is an "LC Admin for AT" for the Area AT (decides for them on the AT Portal)
  $made['lcadmin'][] = db_insert('dh_lc_admin')->fields(array('la_user' => 1, 'la_teacher' => $area_tid, 'la_deleted' => 0, 'la_created_by' => 1, 'la_updated_by' => 1))->execute();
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
  $course = function ($start_days) use ($cen, $LC, &$made) {
    return $made['course'][] = t_make_course(array('c_center' => $cen, 'c_course_type' => $LC, 'c_start' => date('Y-m-d', strtotime("$start_days days")),
      'c_end' => date('Y-m-d', strtotime(($start_days + 45) . ' days')), 'c_processed' => 0, 'c_finalize_mail' => 0));
  };
  $lc = $course(20); $started = $course(-3);
  $new = function ($status = 'A-ATReview', $reco_at = 'Zzq Sbreco', $reco = 'Approved', $area_at = 'Zzq Sbarea', $area = 'Pending', $in = NULL) use (&$lc, &$made) {
    $id = t_make_applicant($in ? $in : $lc, array('a_attended' => 0, 'a_status' => $status, 'a_email' => 'zzqtest-sb@example.invalid', 'a_updated_by' => 0));
    db_delete('dh_applicant_attended')->condition('aa_applicant', $id)->execute();
    db_insert('dh_applicant_lc')->fields(array('al_applicant' => $id, 'al_recommending' => $reco_at, 'al_recommending_approved' => $reco, 'al_area_at' => $area_at,
      'al_area_at_approved' => $area, 'al_recommending_comments' => 'Knows the student', 'al_recommending_auth' => 'zzqRECO' . $id, 'al_area_auth' => 'zzqAREA' . $id))->execute();
    $made['app'][] = $id;
    return $id;
  };
  $run = function ($in) use ($runner) {
    $out = (string) shell_exec('php7.4 ' . escapeshellarg($runner) . ' ' . escapeshellarg(json_encode($in)) . ' 2>&1');
    $res = preg_match('/RESULT:(.*)/', $out, $m) ? json_decode($m[1], TRUE) : NULL;
    $err = preg_match('/ERRORS:(.*)/', $out, $m) ? trim($m[1]) : '';
    $json = preg_match('/^(\{"status".*\})/m', $out, $m) ? json_decode($m[1], TRUE) : NULL;
    $cap = preg_match('/CAPTURE:(.*)/', $out, $m) ? json_decode($m[1], TRUE) : array();
    return array('res' => $res, 'err' => $err, 'json' => $json, 'cap' => (array) $cap, 'raw' => substr($out, 0, 600));
  };
  $row = function ($id) {
    return db_query("select a.a_status, a.a_updated_by, al.al_recommending reco, al.al_recommending_approved r, al.al_area_at area, al.al_area_at_approved ar,
      al.al_area_at_comments ac, al.al_recommending_comments rc, al.al_recommending_auth ra, al.al_area_auth aa
      from dh_applicant a join dh_applicant_lc al on al.al_applicant = a.a_id where a.a_id = :a", array(':a' => $id))->fetchAssoc();
  };
  $logs = function ($id, $like) use ($start) {
    return db_query("select l_msg from dh_log where l_id > :l and l_identifier = :a and l_msg like :m order by l_id", array(':l' => $start['dh_log'], ':a' => (string) $id, ':m' => $like))->fetchCol();
  };
  $status_uid = function ($id) use ($start) {
    return (int) db_query("select l_user from dh_log where l_id > :l and l_identifier = :a and l_event = 'Status Change' and l_msg like '%R-ATReview' order by l_id desc limit 1",
      array(':l' => $start['dh_log'], ':a' => (string) $id))->fetchField();
  };
  $sent = function ($cap) { return array_map(function ($c) { return $c['type'] . ':' . ($c['letter_id'] ? $c['letter_id'] : $c['event']); }, $cap); };
  $b64 = function ($s) { return base64_encode($s); };
  $text = function ($html) { return trim(preg_replace('/\s+/', ' ', html_entity_decode(strip_tags((string) $html), ENT_QUOTES, 'UTF-8'))); };

  echo "Email link (the Area AT's own link)\n";
  $a1 = $new();
  $p = $run(array('do' => 'email', 'args' => array('lc-transfer-trigger.php', $a1, 'back', $b64('The spouse consent is missing. Please talk to the student.'))));
  t_eq(array($p['res']['code'], json_decode($p['res']['out'], TRUE)), array(0, array('ok' => TRUE, 'msg' => 'Sent back to Zzq Sbreco for the Recommending AT review.')), 'E1 send back from the email link: done' . ($p['res'] ? '' : ' ' . $p['raw']));
  $x = $row($a1);
  t_eq(array($x['a_status'], $x['r'], $x['area'], $x['ar']), array('R-ATReview', 'Pending', NULL, 'Pending'), 'E2 ... R-ATReview, Recommending step Pending, Area AT cleared, Area step Pending');
  t_eq($x['ac'], 'Sent back by Area AT "Zzq Sbarea": The spouse consent is missing. Please talk to the student.', 'E3 ... the reason saved as the Area AT comment, with the Area AT\'s name');
  t_eq(array($x['ra'], $x['rc']), array('zzqRECO' . $a1, 'Knows the student'), 'E4 ... the Recommending AT\'s link and earlier comment are kept (the next decision replaces the comment)');
  t_ok($x['aa'] !== 'zzqAREA' . $a1, 'E5 ... the old Area AT link code is gone (that link stops working)');
  t_eq($logs($a1, '%sent back%'), array('AreaT Commented: Sent back by Area AT "Zzq Sbarea": The spouse consent is missing. Please talk to the student.',
    'AreaT Zzq Sbarea sent back to RecoAT Zzq Sbreco (by email link)'), 'E6 ... Activity Log: the reason once (the review-row trigger), then who sent it back to whom');
  t_eq(count(array_filter($logs($a1, 'AreaT Assigned to%'), function ($m) { return trim(substr($m, strlen('AreaT Assigned to'))) === ''; })), 0, 'E7 ... no empty "AreaT Assigned to" line');
  t_eq($status_uid($a1), (int) $uids['COURSE-A-AT-UID'], 'E8 ... the status change is logged under the Area AT email user');
  t_eq($sent($p['cap']), array('r-teacher:' . $lid('Recommending Review'), 'applicant:' . $lid('Area AT Sent Back')), 'E9 ... the review email to the Recommending AT, then the letter to the student');
  $st = isset($p['cap'][1]) ? $text($p['cap'][1]['body']) . ' | ' . $p['cap'][1]['sms'] : '';
  t_ok(strpos($st, 'sent back by the Area Teacher Zzq Sbarea to your Recommending Assistant Teacher Zzq Sbreco') !== FALSE && strpos($st, 'You may contact them') !== FALSE, 'E10 ... the student letter names both teachers');
  t_ok($st !== '' && stripos($st, 'spouse') === FALSE && stripos($st, 'consent') === FALSE, 'E11 ... and never shows the Area AT\'s reason');
  $rv = isset($p['cap'][0]) ? $p['cap'][0]['body'] : '';
  t_ok(strpos($rv, 'zzqRECO' . $a1) !== FALSE, 'E12 ... the review email carries the Recommending AT\'s link');
  // the email link's own rules
  $a2 = $new();
  $p = $run(array('do' => 'email', 'args' => array('lc-transfer-trigger.php', $a2, 'back', $b64('   '))));
  t_eq(array($p['res']['code'], json_decode($p['res']['out'], TRUE)['msg'], $row($a2)['a_status'], count($p['cap'])), array(1, 'Please write why you are sending it back. Nothing was changed.', 'A-ATReview', 0), 'E13 no reason: refused, nothing changed, nothing sent');
  $a3 = $new('R-ATReview', 'Zzq Sbreco', 'Pending', '', 'Pending');
  $p = $run(array('do' => 'email', 'args' => array('lc-transfer-trigger.php', $a3, 'back', $b64('x'))));
  t_eq(array($p['res']['code'], json_decode($p['res']['out'], TRUE)['msg']), array(1, 'This review step is not open yet, so nothing was changed.'), 'E14 still with the Recommending AT: refused');
  $a4 = $new('Received', 'Zzq Sbreco', 'Approved', 'Zzq Sbarea', 'Approved');
  $p = $run(array('do' => 'email', 'args' => array('lc-transfer-trigger.php', $a4, 'back', $b64('x'))));
  t_eq(array($p['res']['code'], json_decode($p['res']['out'], TRUE)['msg'], $row($a4)['a_status']), array(1, 'This review step is already decided, so nothing was changed.', 'Received'), 'E15 Area AT already decided: refused');
  $a5 = $new('A-ATReview', 'Zzq Sbreco', 'Approved', 'Zzq Sbarea', 'Pending', $started);
  $p = $run(array('do' => 'email', 'args' => array('lc-transfer-trigger.php', $a5, 'back', $b64('x'))));
  t_eq(array($p['res']['code'], json_decode($p['res']['out'], TRUE)['msg']), array(1, 'The course has already started, so nothing was changed.'), 'E16 course started: refused');
  $a6 = $new('A-ATReview', 'Zzq Sbarea', 'Approved', 'Zzq Sbarea', 'Pending');
  $p = $run(array('do' => 'email', 'args' => array('lc-transfer-trigger.php', $a6, 'back', $b64('x'))));
  t_eq(array($p['res']['code'], json_decode($p['res']['out'], TRUE)['msg'], $row($a6)['a_status']), array(1, 'The same teacher did both reviews, so it cannot be sent back. Nothing was changed.', 'A-ATReview'), 'E17 same teacher for both reviews: refused');
  $p = $run(array('do' => 'email', 'args' => array('lc-transfer-trigger.php', $a2, 'back', '%%%')));
  t_eq($p['res']['code'], 1, 'E18 an unreadable reason: refused');
  $a7 = $new('A-ATReview', 'Zzq Sbnoemail');
  $p = $run(array('do' => 'email', 'args' => array('lc-transfer-trigger.php', $a7, 'back', $b64('Please check the dates'))));
  $x = $row($a7);
  t_eq(array($p['res']['code'], $x['a_status'], $x['r'], $x['area']), array(0, 'R-ATTransfer', 'Pending', NULL), 'E19 Recommending AT without an email: to the centre (R-ATTransfer), as for any review email that cannot go');
  t_eq($sent($p['cap']), array('applicant:' . $lid('Recommending AT Returned')), 'E20 ... the student gets the usual "Returned" letter, not "Area AT Sent Back"');
  t_eq(json_decode($p['res']['out'], TRUE)['msg'], 'Sent back. Zzq Sbnoemail has no email in DIPI, so the application went to the centre.', 'E21 ... and the Area AT is told so');

  echo "AT Portal\n";
  $a8 = $new();
  $f = $run(array('do' => 'form', 'app' => $a8, 'name' => 'zzqsbadmin'));
  t_eq($f['res'], array('', 'Approved', 'Rejected', 'Transfer', 'SendBack'), 'P1 the Area step offers "Send back to Recommending AT"' . ($f['res'] ? '' : ' ' . $f['raw']));
  $f = $run(array('do' => 'form', 'app' => $a6, 'name' => 'zzqsbadmin'));
  t_ok(is_array($f['res']) && !in_array('SendBack', $f['res']), 'P2 ... not when the same teacher did both reviews');
  $p = $run(array('do' => 'portal', 'app' => $a8, 'name' => 'zzqsbadmin', 'req' => array('action' => 'SendBack', 'comments' => '')));
  t_eq(array($p['err'], $row($a8)['a_status']), array('Please write why you are sending it back.', 'A-ATReview'), 'P3 no reason: refused');
  $p = $run(array('do' => 'portal', 'app' => $a8, 'name' => 'zzqsbadmin', 'req' => array('action' => 'SendBack', 'comments' => 'Wrong Area AT chosen', 'transfer_area_teacher' => 'Zzq Sbother')));
  $x = $row($a8);
  t_eq(array($x['a_status'], $x['r'], $x['area']), array('R-ATReview', 'Pending', NULL), 'P4 sent back (a teacher left in the hidden transfer list is ignored)');
  t_eq($x['ac'], 'Sent back by user "zzqsbadmin" on behalf of Area AT "Zzq Sbarea": Wrong Area AT chosen', 'P5 an LC Admin for the Area AT: the note says on whose behalf');
  t_eq($sent($p['cap']), array('r-teacher:' . $lid('Recommending Review'), 'applicant:' . $lid('Area AT Sent Back')), 'P6 ... the same two emails');
  t_eq($status_uid($a8), 1, 'P7 ... the status change is logged under the user who did it');
  // the Recommending AT decides again on the AT Portal and chooses another Area AT
  $p = $run(array('do' => 'portal', 'app' => $a8, 'name' => 'zqb9.m', 'req' => array('action' => 'Approved', 'area_teacher' => 'Zzq Sbother', 'comments' => 'Checked again')));
  $x = $row($a8);
  t_eq(array($x['a_status'], $x['r'], $x['area'], $x['rc']), array('A-ATReview', 'Approved', 'Zzq Sbother', 'Checked again'), 'P8 the Recommending AT approves again with another Area AT');
  t_ok(in_array('a-teacher:' . $lid('Area Teacher Review'), $sent($p['cap'])), 'P9 ... the new Area AT gets the review email');

  echo "Centre (search page)\n";
  $a9 = $new();
  $p = $run(array('do' => 'search', 'app' => $a9, 'name' => 'zzqcentre', 'req' => array('s' => 'SendBack-R-AT', 'l' => 0, 'c' => '')));
  t_eq(array($p['json']['status'], $p['json']['msg'], $row($a9)['a_status']), array('Failed', 'Please write why you are sending it back. Nothing was changed.', 'A-ATReview'), 'C1 no reason: refused');
  $p = $run(array('do' => 'search', 'app' => $a9, 'name' => 'zzqcentre', 'req' => array('s' => 'SendBack-R-AT', 'l' => 0, 'c' => 'Teacher asked by phone')));
  $x = $row($a9);
  t_eq(array($p['json']['status'], $p['json']['newstatus'], $x['a_status'], $x['area']), array('OK', 'R-ATReview', 'R-ATReview', NULL), 'C2 sent back by the centre' . ($p['json'] ? '' : ' ' . $p['raw']));
  t_eq($x['ac'], 'Sent back by user "zzqcentre" on behalf of Area AT "Zzq Sbarea": Teacher asked by phone', 'C3 ... on behalf of the Area AT');
  t_eq($sent($p['cap']), array('r-teacher:' . $lid('Recommending Review'), 'applicant:' . $lid('Area AT Sent Back')), 'C4 ... the same two emails');
  $p = $run(array('do' => 'search', 'app' => $a9, 'name' => 'zzqcentre', 'req' => array('s' => 'SendBack-R-AT', 'l' => 0, 'c' => 'again')));
  t_eq(array($p['json']['status'], $p['json']['msg']), array('Failed', 'This application is not waiting for the Area AT, so nothing was changed.'), 'C5 not with the Area AT any more: refused');

  echo "The student letter\n";
  $l = db_query("select l_event, l_course_type, l_subject, l_body, l_sms from dh_letter where l_id = :l", array(':l' => $lid('Area AT Sent Back')))->fetchAssoc();
  t_eq(array($l['l_event'], (int) $l['l_course_type']), array(DH_LETTER_LC_AUTO_STATUS, 0), 'L1 "Area AT Sent Back" is an automatic LC letter for all course types');
  t_ok(strpos($l['l_body'], '[PreviousAreaTeacher]') !== FALSE && strpos($l['l_body'], '[RecommendingAT]') !== FALSE && strpos($l['l_sms'], '[PreviousAreaTeacher]') !== FALSE, 'L2 ... text and SMS use both teacher names');
  t_eq(dh_letter_lc_role(array('l_event' => DH_LETTER_LC_AUTO_STATUS, 'l_name' => 'Area AT Sent Back')), 'a_sent_back', 'L3 ... and it is a locked LC letter (name and status cannot be changed)');
}
finally {
  if ($made['app']) {
    foreach (array('dh_applicant_attended' => 'aa_applicant', 'dh_applicant_lc' => 'al_applicant', 'dh_applicant_course' => 'ac_applicant', 'dh_application_tag' => 'at_application',
        'dh_application_tag_log' => 'atl_application', 'dh_applicant' => 'a_id') as $t => $col)
      db_delete($t)->condition($col, $made['app'], 'IN')->execute();
    db_query("delete from dh_log where l_id > :l and l_identifier in (:a)", array(':l' => $start['dh_log'], ':a' => array_map('strval', $made['app'])));
  }
  $newtags = db_query("select t_id from dh_tag where t_id > :t", array(':t' => $start['dh_tag']))->fetchCol();
  if ($newtags) { db_delete('dh_tag_log')->condition('tl_tag', $newtags, 'IN')->execute(); db_delete('dh_tag')->condition('t_id', $newtags, 'IN')->execute(); }
  foreach ($made['course'] as $c) { db_delete('dh_course')->condition('c_id', $c)->execute(); db_delete('dh_course_log')->condition('crl_course', $c)->execute(); }
  if ($made['letter']) db_delete('dh_letter')->condition('l_id', $made['letter'], 'IN')->execute();
  if ($made['field']) db_delete('dh_letter_fields')->condition('lf_id', $made['field'], 'IN')->execute();
  if ($made['lcadmin']) db_delete('dh_lc_admin')->condition('la_id', $made['lcadmin'], 'IN')->execute();
  if ($made['centre']) { db_delete('dh_center')->condition('c_id', $made['centre'])->execute(); db_query("delete from dh_log where l_id > :l and l_center = :c", array(':l' => $start['dh_log'], ':c' => $made['centre'])); }
  if ($made['teacher']) { db_delete('dh_teacher')->condition('t_id', $made['teacher'], 'IN')->execute(); db_delete('dh_teacher_log')->condition('tl_teacher', $made['teacher'], 'IN')->execute(); }
  @unlink($runner);
  echo '  cleanup: ' . count($made['app']) . ' made-up applicants, ' . count($made['teacher']) . " teachers\n";
}
t_ok((int) db_query("select count(*) from dh_applicant where a_email = 'zzqtest-sb@example.invalid'")->fetchField() === 0
  && (int) db_query("select count(*) from dh_teacher where t_code like 'ZQB_'")->fetchField() === 0
  && (int) db_query("select count(*) from dh_center where c_name like 'Zzqtest Centre%'")->fetchField() === 0, 'X1 nothing left behind');
t_done();
