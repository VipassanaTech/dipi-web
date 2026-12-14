<?php
// AT Portal long-course review form (owner, 13 Dec 2026): DIPI must do what the teacher chose in "Action", never what is
// left in a teacher box that the page hid when the Action changed.
//   - Area AT step: Transfer + a teacher, then Approve / Reject: approves / rejects (it used to TRANSFER).
//   - Recommending AT step: Approve + an Area AT, then Reject / Transfer to Registrar: the Area AT is not saved (it was,
//     and that Area AT then got Approve / Reject buttons on a rejected application).
//   - Area AT step buttons only when the Recommending AT approved; a decision there is refused otherwise.
//   - No Action chosen: refused, nothing saved.
//   - The page clears a hidden teacher box when the Action changes.
// (A rejection at either step ends as status Rejected: update_status_external.)
// Every action runs in its own PHP process with letters RECORDED instead of sent, on a made-up centre with a copy of the
// template's letters, made-up teachers and applicants; all deleted at the end.
// Run: php7.4 sites/all/modules/dh_manageapp/tests/test-atportal-leftover-choice.php
require __DIR__ . '/lib.php';

$LC = 13;      // 45-DayOSC
$runner = tempnam(sys_get_temp_dir(), 'zzq-leftover-');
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
  case "form": $_GET["q"] = "lc-review/app/" . (int) $in["app"]; $f = drupal_get_form("dh_atportal_review_form", (int) $in["app"]);
    $js = ""; foreach (drupal_add_js() as $k => $v) if (is_array($v) && isset($v["type"]) && $v["type"] == "inline" && strpos((string) $v["data"], "check_required") !== FALSE) $js = $v["data"];
    echo "RESULT:" . json_encode(array("options" => isset($f["action"]["#options"]) ? array_keys($f["action"]["#options"]) : NULL, "js" => $js)) . "\n"; break;
  case "portal": $_GET["q"] = "lc-review/app/" . (int) $in["app"];
    $form = array(); $fs = array("input" => $in["req"]); dh_atportal_review_form_validate($form, $fs);
    if ($e = form_get_errors()) { echo "ERRORS:" . implode(" | ", $e) . "\n"; break; }
    try { dh_atportal_review_form_submit($form, $fs); } catch (Exception $x) { if (get_class($x) != "DrupalGotoException") echo "EXC:" . $x->getMessage() . "\n"; }
    echo "RESULT:" . json_encode(drupal_get_messages()) . "\n"; break;
}
');
$made = array('centre' => 0, 'course' => array(), 'app' => array(), 'teacher' => array(), 'letter' => array(), 'field' => array());
$max = function ($t, $col) { return (int) db_query("select coalesce(max($col), 0) from $t")->fetchField(); };
$start = array('dh_tag' => $max('dh_tag', 't_id'), 'dh_log' => $max('dh_log', 'l_id'));
try {
  $teacher = function ($code, $g, $last, $flags = array()) use (&$made) {
    return $made['teacher'][] = db_insert('dh_teacher')->fields(array_merge(array('t_code' => $code, 't_gender' => $g, 't_f_name' => 'Zzq', 't_l_name' => $last, 't_status' => 'Active',
      't_email' => 'zzqtest-' . strtolower($last) . '@example.invalid', 't_created_by' => 0, 't_updated_by' => 0), $flags))->execute();
  };
  $teacher('ZQL9', 'M', 'Lcreco'); $teacher('ZQL8', 'F', 'Lcarea', array('t_full_t' => 1)); $teacher('ZQL7', 'F', 'Lcother', array('t_full_t' => 1));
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
  $lc = $made['course'][] = t_make_course(array('c_center' => $cen, 'c_course_type' => $LC, 'c_start' => date('Y-m-d', strtotime('20 days')),
    'c_end' => date('Y-m-d', strtotime('65 days')), 'c_processed' => 0, 'c_finalize_mail' => 0));
  $new = function ($status, $reco, $area_at, $area = 'Pending') use ($lc, &$made) {
    $id = t_make_applicant($lc, array('a_attended' => 0, 'a_status' => $status, 'a_email' => 'zzqtest-lo@example.invalid', 'a_updated_by' => 0));
    db_delete('dh_applicant_attended')->condition('aa_applicant', $id)->execute();
    db_insert('dh_applicant_lc')->fields(array('al_applicant' => $id, 'al_recommending' => 'Zzq Lcreco', 'al_recommending_approved' => $reco, 'al_area_at' => $area_at,
      'al_area_at_approved' => $area, 'al_recommending_comments' => $reco == 'Pending' ? NULL : 'Knows the student', 'al_recommending_auth' => 'zzqRECO' . $id, 'al_area_auth' => 'zzqAREA' . $id))->execute();
    $made['app'][] = $id;
    return $id;
  };
  $run = function ($in) use ($runner) {
    $out = (string) shell_exec('php7.4 ' . escapeshellarg($runner) . ' ' . escapeshellarg(json_encode($in)) . ' 2>&1');
    $res = preg_match('/RESULT:(.*)/', $out, $m) ? json_decode($m[1], TRUE) : NULL;
    $err = preg_match('/ERRORS:(.*)/', $out, $m) ? trim($m[1]) : '';
    $cap = preg_match('/CAPTURE:(.*)/', $out, $m) ? json_decode($m[1], TRUE) : array();
    $msgs = array();
    if (is_array($res)) foreach ($res as $type => $list) if (is_array($list) && in_array($type, array('status', 'error', 'warning'), TRUE)) foreach ($list as $one) $msgs[] = "$type: " . strip_tags($one);
    return array('res' => $res, 'err' => $err, 'msgs' => $msgs, 'cap' => (array) $cap, 'raw' => substr($out, 0, 600));
  };
  $row = function ($id) {
    return db_query("select a.a_status s, al.al_recommending_approved r, al.al_area_at area, al.al_area_at_approved ar, al.al_area_at_comments ac, al.al_recommending_comments rc
      from dh_applicant a join dh_applicant_lc al on al.al_applicant = a.a_id where a.a_id = :a", array(':a' => $id))->fetchAssoc();
  };
  $transfers = function ($id) use ($start) {
    return (int) db_query("select count(*) from dh_log where l_id > :l and l_identifier = :a and l_msg like 'AreaT Transfer from %'", array(':l' => $start['dh_log'], ':a' => (string) $id))->fetchField();
  };
  $area = 'zql8.f'; $reco = 'zql9.m';

  echo "Area AT step: Transfer, then another choice\n";
  $a1 = $new('A-ATReview', 'Approved', 'Zzq Lcarea');
  $p = $run(array('do' => 'portal', 'app' => $a1, 'name' => $area, 'req' => array('action' => 'Approved', 'transfer_area_teacher' => 'Zzq Lcother', 'comments' => 'Good practice')));
  $x = $row($a1);
  t_eq(array($x['s'], $x['ar'], $x['area'], $x['ac']), array('Received', 'Approved', 'Zzq Lcarea', 'Good practice'), 'A1 Transfer + teacher, then Approve: APPROVED, the Area AT unchanged');
  t_eq($transfers($a1), 0, 'A2 ... and no transfer');
  $a2 = $new('A-ATReview', 'Approved', 'Zzq Lcarea');
  $p = $run(array('do' => 'portal', 'app' => $a2, 'name' => $area, 'req' => array('action' => 'Rejected', 'transfer_area_teacher' => 'Zzq Lcother', 'comments' => 'Gap in practice')));
  $x = $row($a2);
  t_eq(array($x['s'], $x['ar'], $x['area'], $x['ac']), array('Rejected', 'Rejected', 'Zzq Lcarea', 'Gap in practice'), 'A3 Transfer + teacher, then Reject: REJECTED, the Area AT unchanged');
  t_eq($transfers($a2), 0, 'A4 ... and no transfer');
  $a3 = $new('A-ATReview', 'Approved', 'Zzq Lcarea');
  $p = $run(array('do' => 'portal', 'app' => $a3, 'name' => $area, 'req' => array('action' => 'Transfer', 'transfer_area_teacher' => 'Zzq Lcother', 'comments' => 'Busy')));
  $x = $row($a3);
  t_eq(array($x['s'], $x['ar'], $x['area']), array('A-ATReview', 'Pending', 'Zzq Lcother'), 'A5 a real Transfer still transfers');
  t_eq($transfers($a3), 1, 'A6 ... logged as a transfer');
  $a4 = $new('A-ATReview', 'Approved', 'Zzq Lcarea');
  $before = $row($a4);
  $p = $run(array('do' => 'portal', 'app' => $a4, 'name' => $area, 'req' => array('action' => '', 'transfer_area_teacher' => 'Zzq Lcother', 'comments' => 'x')));
  t_eq(array($p['err'], $row($a4), $transfers($a4)), array('Please choose an Action.', $before, 0), 'A7 no Action chosen (a teacher left in the hidden box): refused, nothing changed');
  $p = $run(array('do' => 'portal', 'app' => $a4, 'name' => $area, 'req' => array('action' => 'Transfer', 'transfer_area_teacher' => '', 'comments' => 'x')));
  t_eq(array($p['err'], $row($a4)), array('Please select the new Area teacher.', $before), 'A8 Transfer without a teacher: refused as before');

  echo "Recommending AT step: Approve + Area AT, then another choice\n";
  $r1 = $new('R-ATReview', 'Pending', NULL);
  $p = $run(array('do' => 'portal', 'app' => $r1, 'name' => $reco, 'req' => array('action' => 'Rejected', 'area_teacher' => 'Zzq Lcarea', 'comments' => 'Too soon')));
  $x = $row($r1);
  t_eq(array($x['s'], $x['r'], $x['area'], $x['rc']), array('Rejected', 'Rejected', NULL, 'Too soon'), 'R1 Approve + Area AT, then Reject: rejected, NO Area AT saved');
  $r2 = $new('R-ATReview', 'Pending', NULL);
  $p = $run(array('do' => 'portal', 'app' => $r2, 'name' => $reco, 'req' => array('action' => 'Transfer to Registrar', 'area_teacher' => 'Zzq Lcarea', 'comments' => 'Not my student')));
  $x = $row($r2);
  t_eq(array($x['s'], $x['r'], $x['area']), array('R-ATTransfer', 'Transfer to Registrar', NULL), 'R2 Approve + Area AT, then Transfer to Registrar: NO Area AT saved');
  $r3 = $new('R-ATReview', 'Pending', NULL);
  $p = $run(array('do' => 'portal', 'app' => $r3, 'name' => $reco, 'req' => array('action' => 'Approved', 'area_teacher' => 'Zzq Lcarea', 'comments' => 'Known to me')));
  $x = $row($r3);
  t_eq(array($x['s'], $x['r'], $x['area'], $x['rc']), array('A-ATReview', 'Approved', 'Zzq Lcarea', 'Known to me'), 'R3 Approve with an Area AT still works');
  $r4 = $new('R-ATReview', 'Pending', NULL);
  $before = $row($r4);
  $p = $run(array('do' => 'portal', 'app' => $r4, 'name' => $reco, 'req' => array('action' => 'Approved', 'area_teacher' => '', 'comments' => 'x')));
  t_eq(array($p['err'], $row($r4)), array('Please select the Area teacher.', $before), 'R4 Approve without an Area AT: refused, nothing changed');
  $p = $run(array('do' => 'portal', 'app' => $r4, 'name' => $reco, 'req' => array('action' => 'Approved', 'comments' => 'x')));
  $x = $row($r4);
  t_eq(array($x['s'], $x['r'], $x['ar']), array('R-ATReview', 'Pending', 'Pending'), 'R5 an Approve with no Area AT box at all (old page): the Area step is NOT decided');
  $p = $run(array('do' => 'portal', 'app' => $r4, 'name' => $reco, 'req' => array('action' => '', 'area_teacher' => 'Zzq Lcarea', 'comments' => 'x')));
  t_eq(array($p['err'], $row($r4)), array('Please choose an Action.', $before), 'R6 no Action chosen: refused, nothing changed');

  echo "Recommending AT rejected, an Area AT name left on it (the 15 old cases)\n";
  $s1 = $new('Rejected', 'Rejected', 'Zzq Lcarea');
  $f = $run(array('do' => 'form', 'app' => $s1, 'name' => $area));
  t_eq(is_array($f['res']) ? $f['res']['options'] : 'no result: ' . $f['raw'], NULL, 'S1 the Area AT gets no Action buttons on it');
  $before = $row($s1);
  $p = $run(array('do' => 'portal', 'app' => $s1, 'name' => $area, 'req' => array('action' => 'Approved', 'comments' => 'x')));
  t_eq(array($p['err'], $row($s1)), array('The Recommending AT has not approved this application, so the Area AT cannot decide it. Nothing was changed.', $before), 'S2 an Approve posted anyway: refused, still rejected');
  $p = $run(array('do' => 'portal', 'app' => $s1, 'name' => $area, 'req' => array('action' => 'Transfer', 'transfer_area_teacher' => 'Zzq Lcother', 'comments' => 'x')));
  t_eq(array($p['err'], $row($s1)), array('The Recommending AT has not approved this application, so the Area AT cannot decide it. Nothing was changed.', $before), 'S3 a Transfer posted anyway: refused');

  echo "The page\n";
  $a5 = $new('A-ATReview', 'Approved', 'Zzq Lcarea');
  $f = $run(array('do' => 'form', 'app' => $a5, 'name' => $area));
  t_eq($f['res']['options'], array('', 'Approved', 'Rejected', 'Transfer', 'SendBack'), 'P1 the Area step still offers Approve, Reject, Transfer and Send back');
  $r5 = $new('R-ATReview', 'Pending', NULL);
  $g = $run(array('do' => 'form', 'app' => $r5, 'name' => $reco));
  t_eq($g['res']['options'], array('', 'Approved', 'Rejected', 'Transfer to Registrar', 'TransferReco'), 'P2 the Recommending step choices unchanged');
  $js = (string) $f['res']['js'];
  foreach (array('transfer-area-teacher', 'transfer-reco-teacher', 'area-teacher') as $box)
    t_ok(preg_match('/#edit-' . preg_quote($box, '/') . '"\)\.val\(""\)/', $js) === 1, "P3 the page clears the hidden $box box when the Action changes");
  $tmp = tempnam(sys_get_temp_dir(), 'zzq-js-') . '.js';
  file_put_contents($tmp, 'var jQuery = function(){}; ' . $js);
  exec('node --check ' . escapeshellarg($tmp) . ' 2>&1', $o, $rc);
  @unlink($tmp);
  t_eq($rc, 0, 'P4 the page script has no syntax error' . ($rc ? ' ' . implode(' ', $o) : ''));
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
  if ($made['centre']) { db_delete('dh_center')->condition('c_id', $made['centre'])->execute(); db_query("delete from dh_log where l_id > :l and l_center = :c", array(':l' => $start['dh_log'], ':c' => $made['centre'])); }
  if ($made['teacher']) { db_delete('dh_teacher')->condition('t_id', $made['teacher'], 'IN')->execute(); db_delete('dh_teacher_log')->condition('tl_teacher', $made['teacher'], 'IN')->execute(); }
  @unlink($runner);
  echo '  cleanup: ' . count($made['app']) . ' made-up applicants, ' . count($made['teacher']) . " teachers\n";
}
t_ok((int) db_query("select count(*) from dh_applicant where a_email = 'zzqtest-lo@example.invalid'")->fetchField() === 0
  && (int) db_query("select count(*) from dh_teacher where t_code like 'ZQL_'")->fetchField() === 0
  && (int) db_query("select count(*) from dh_center where c_name like 'Zzqtest Centre%'")->fetchField() === 0, 'X1 nothing left behind');
t_done();
