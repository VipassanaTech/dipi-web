<?php
// The two applicant-site LC pages (dipi-applicant repo, applicant.vridhamma.org), run for real with php7.3 like prod's
// web server, against the local database (29 Nov 2026):
//   review-lc.php       the teachers' email review link: "Transfer to another Recommending AT" / "Transfer to another
//                       Area AT" (through DIPI's lc-transfer-trigger.php), next to the old Approve / Reject / Transfer.
//   choose-teacher.php  the student's link: works only while the application waits in R-ATTransfer; a link that no
//                       longer works says so in one clear message.
// The pages' calls into DIPI (status-trigger.php, lc-transfer-trigger.php) go through stand-in scripts that run the real
// DIPI code (update_status_external, dh_lc_transfer_cli) with letters RECORDED instead of sent. Made-up centre (with a
// copy of the template's letters), teachers and applicants; all deleted at the end, with the temporary folder.
// The applicant repo is at /dhamma1/web/dipi-applicant (or set DIPI_APPLICANT_DIR).
// Run: php7.4 sites/all/modules/dh_manageapp/tests/test-applicant-lc-pages.php
require __DIR__ . '/lib.php';

$APPDIR = getenv('DIPI_APPLICANT_DIR') ? getenv('DIPI_APPLICANT_DIR') : '/dhamma1/web/dipi-applicant';
if (!is_file("$APPDIR/review-lc.php") || !is_file("$APPDIR/choose-teacher.php")) { echo "Applicant repo not found at $APPDIR\n"; t_ok(FALSE, 'applicant repo found'); t_done(); }
$LC = 13;      // 45-DayOSC
$H = sys_get_temp_dir() . '/zzq-applicant-pages-' . getmypid();
mkdir("$H/app", 0700, TRUE); mkdir("$H/vendor", 0700, TRUE);
chmod($H, 0700);
global $databases;
$d = $databases['default']['default'];
file_put_contents("$H/constants.inc", "<?php\n\$DB_HOST = " . var_export($d['host'], TRUE) . "; \$DB_USER = " . var_export($d['username'], TRUE) . "; \$DB_PASS = " . var_export($d['password'], TRUE) .
  "; \$DB_NAME = " . var_export($d['database'], TRUE) . "; \$DB_PORT = " . (int) (!empty($d['port']) ? $d['port'] : 3306) . "; \$APP_ROOT = " . var_export("$H/app", TRUE) . ";\n");
file_put_contents("$H/vendor/autoload.php", "<?php\n");
file_put_contents("$H/dana-s3.inc", "<?php\nfunction s3_get_file() { return array('success' => FALSE, 'message' => 'stub', 'data' => ''); }\nfunction watchdog() {}\n");
// the DIPI side, with letters recorded (appended to capture.json)
file_put_contents("$H/dipi-runner.php", '<?php
define("DRUPAL_ROOT", getcwd()); $_SERVER["REMOTE_ADDR"] = "127.0.0.1"; $_SERVER["HTTP_HOST"] = "localhost"; $_SERVER["SCRIPT_NAME"] = "/index.php";
require_once DRUPAL_ROOT . "/includes/bootstrap.inc"; drupal_bootstrap(DRUPAL_BOOTSTRAP_FULL);
if (stripos(db_query("select @@hostname")->fetchField(), "vri") !== FALSE) exit("refusing\n");
$GLOBALS["conf"]["mailgun_key"] = "zzq-no-mail"; $GLOBALS["conf"]["mode_test_emails"] = "";
$GLOBALS["dh_letter_capture"] = array();
$cap = $argv[1];
register_shutdown_function(function () use ($cap) {
  $old = is_file($cap) ? json_decode(file_get_contents($cap), TRUE) : array();
  file_put_contents($cap, json_encode(array_merge((array) $old, $GLOBALS["dh_letter_capture"])));
});
if ($argv[2] == "status") update_status_external((int) $argv[3], $argv[4]);
if ($argv[2] == "transfer") { $r = dh_lc_transfer_cli(array_merge(array("lc-transfer-trigger.php"), array_slice($argv, 3))); echo $r["out"] . "\n"; exit($r["code"]); }
');
// stand-ins for the two DIPI scripts the pages run (by /usr/bin/php in $APP_ROOT): note the call, run the real DIPI code
$fwd = function ($do) use ($H) {
  return '<?php
file_put_contents(' . var_export("$H/calls.log", TRUE) . ', json_encode(array(' . var_export($do, TRUE) . ', array_slice($argv, 1))) . "\n", FILE_APPEND);
passthru("cd " . escapeshellarg(' . var_export(DRUPAL_ROOT, TRUE) . ') . " && php7.4 " . escapeshellarg(' . var_export("$H/dipi-runner.php", TRUE) . ') . " " .
  escapeshellarg(' . var_export("$H/capture.json", TRUE) . ') . " ' . $do . ' " . implode(" ", array_map("escapeshellarg", array_slice($argv, 1))), $code);
exit($code);
';
};
file_put_contents("$H/app/status-trigger.php", $fwd('status'));
file_put_contents("$H/app/lc-transfer-trigger.php", $fwd('transfer'));
// runs one request of a page, like the web server would
file_put_contents("$H/page.php", '<?php
$in = json_decode($argv[1], TRUE);
$_SERVER["REQUEST_METHOD"] = $in["method"]; $_SERVER["HTTP_HOST"] = "localhost";
$_GET = $in["get"]; $_POST = $in["post"]; $_REQUEST = array_merge($_GET, $_POST);
chdir(__DIR__);
include $in["page"];
');
$page = function ($file, $get, $post = NULL) use ($H, $APPDIR) {
  @unlink("$H/capture.json"); @unlink("$H/calls.log");
  $in = array('page' => "$APPDIR/$file", 'method' => $post === NULL ? 'GET' : 'POST', 'get' => $get, 'post' => $post === NULL ? array() : $post);
  $html = (string) shell_exec('cd ' . escapeshellarg($H) . ' && php7.3 ' . escapeshellarg("$H/page.php") . ' ' . escapeshellarg(json_encode($in)) . ' 2>&1');
  $cap = is_file("$H/capture.json") ? json_decode(file_get_contents("$H/capture.json"), TRUE) : array();
  $calls = is_file("$H/calls.log") ? array_map(function ($l) { return json_decode($l, TRUE); }, array_filter(explode("\n", file_get_contents("$H/calls.log")))) : array();
  return array('html' => $html, 'cap' => $cap, 'calls' => $calls);
};
$text = function ($html) { return trim(preg_replace('/\s+/', ' ', html_entity_decode(strip_tags($html), ENT_QUOTES, 'UTF-8'))); };
$select = function ($html, $name) {
  if (!preg_match('/<select[^>]*name="' . preg_quote($name, '/') . '"[^>]*>(.*?)<\/select>/s', $html, $m)) return NULL;
  preg_match_all('/<option value="([^"]*)"/', $m[1], $o);
  return array_values(array_filter(array_map(function ($v) { return html_entity_decode($v, ENT_QUOTES, 'UTF-8'); }, $o[1]), 'strlen'));
};
$radios = function ($html) { preg_match_all('/name="status" value="([^"]+)"/', $html, $m); return $m[1]; };

$made = array('centre' => 0, 'course' => array(), 'app' => array(), 'teacher' => array(), 'letter' => array(), 'field' => array());
$max = function ($t, $col) { return (int) db_query("select coalesce(max($col), 0) from $t")->fetchField(); };
$start = array('dh_tag' => $max('dh_tag', 't_id'), 'dh_log' => $max('dh_log', 'l_id'));
try {
  $teacher = function ($code, $g, $last, $flags = array(), $email = TRUE) use (&$made) {
    $made['teacher'][] = db_insert('dh_teacher')->fields(array_merge(array('t_code' => $code, 't_gender' => $g, 't_f_name' => 'Zzq', 't_l_name' => $last, 't_status' => 'Active',
      't_email' => $email ? 'zzqtest-' . strtolower($last) . '@example.invalid' : '', 't_created_by' => 0, 't_updated_by' => 0), $flags))->execute();
  };
  $teacher('ZZQ9', 'M', 'Recoteacher'); $teacher('ZZQ7', 'M', 'Othereco'); $teacher('ZZQ6', 'M', 'Noemail', array(), FALSE);
  $teacher('ZZQ8', 'F', 'Areateacher', array('t_full_t' => 1)); $teacher('ZZQ5', 'F', 'Otherarea', array('t_full_t' => 1)); $teacher('ZZQ4', 'F', 'Notarea');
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
  $sent = function ($cap) { return array_map(function ($c) { return $c['type'] . ':' . ($c['letter_id'] ? $c['letter_id'] : $c['event']); }, (array) $cap); };
  $lc = $made['course'][] = t_make_course(array('c_center' => $cen, 'c_course_type' => $LC, 'c_start' => date('Y-m-d', strtotime('+20 days')),
    'c_end' => date('Y-m-d', strtotime('+65 days')), 'c_processed' => 0, 'c_finalize_mail' => 0));
  $new = function ($status, $reco_at, $reco, $area_at, $area, $choose = NULL) use ($lc, &$made) {
    $id = t_make_applicant($lc, array('a_attended' => 0, 'a_status' => $status, 'a_email' => 'zzqtest-ap@example.invalid', 'a_updated_by' => 0));
    db_delete('dh_applicant_attended')->condition('aa_applicant', $id)->execute();
    db_insert('dh_applicant_lc')->fields(array('al_applicant' => $id, 'al_recommending' => $reco_at, 'al_recommending_approved' => $reco, 'al_area_at' => $area_at,
      'al_area_at_approved' => $area, 'al_recommending_auth' => 'zzqRECO' . $id, 'al_area_auth' => 'zzqAREA' . $id, 'al_choose_auth' => $choose))->execute();
    $made['app'][] = $id;
    return $id;
  };
  $row = function ($id) {
    return db_query("select a.a_status, al.al_recommending, al.al_recommending_approved r, al.al_area_at, al.al_area_at_approved ar, al.al_recommending_auth ra, al.al_area_auth aa, al.al_choose_auth ca
      from dh_applicant a join dh_applicant_lc al on al.al_applicant = a.a_id where a.a_id = :a", array(':a' => $id))->fetchAssoc();
  };
  $logs = function ($id, $like) use ($start) {
    return db_query("select l_msg from dh_log where l_id > :l and l_identifier = :a and l_msg like :m order by l_id", array(':l' => $start['dh_log'], ':a' => (string) $id, ':m' => $like))->fetchCol();
  };

  // ===== review-lc.php: Recommending AT link
  $a1 = $new('R-ATReview', 'Zzq Recoteacher', 'Pending', '', 'Pending');
  $p = $page('review-lc.php', array('t' => 'r', 'authcode' => 'zzqRECO' . $a1, 'stage' => '1'));
  t_eq($radios($p['html']), array('Rejected', 'Approved', 'Transfer', 'TransferReco'), 'R1 reco link: Reject / Approve / Transfer to Registrar / Transfer to another Recommending AT');
  t_ok(strpos($text($p['html']), 'Transfer to another Recommending AT') !== FALSE, 'R2 ... the new choice is named in words');
  $list = $select($p['html'], 'transfer_teacher');
  t_ok(is_array($list) && in_array('Zzq Othereco', $list) && !in_array('Zzq Noemail', $list) && !in_array('Zzq Recoteacher', $list),
    'R3 ... its teacher list: Active teachers with an email, not the present one');
  $p = $page('review-lc.php', array('t' => 'r'), array('authcode' => 'zzqRECO' . $a1, 'stage' => '2', 'status' => 'TransferReco', 'transfer_teacher' => 'Zzq Noemail', 'comments' => 'x'));
  t_ok(strpos($text($p['html']), 'Please choose a teacher from the list. Nothing was changed.') !== FALSE, 'R4 a teacher not in the list (hand-made post): refused');
  t_eq(array($row($a1)['al_recommending'], count($p['calls'])), array('Zzq Recoteacher', 0), 'R5 ... nothing changed, DIPI not called');
  $p = $page('review-lc.php', array('t' => 'r'), array('authcode' => 'zzqRECO' . $a1, 'stage' => '2', 'status' => 'TransferReco', 'transfer_teacher' => '', 'comments' => 'x'));
  t_ok(strpos($text($p['html']), 'Please choose a teacher from the list. Nothing was changed.') !== FALSE, 'R6 no teacher chosen: refused');
  $p = $page('review-lc.php', array('t' => 'r'), array('authcode' => 'zzqRECO' . $a1, 'stage' => '2', 'status' => 'TransferReco', 'transfer_teacher' => 'Zzq Othereco',
    'comments' => 'वे इस विद्यार्थी को जानते हैं'));
  t_ok(strpos($text($p['html']), 'Thank you. Sent to Zzq Othereco for the Recommending AT review.') !== FALSE, 'R7 transfer to another Recommending AT: done');
  $x = $row($a1);
  t_eq(array($x['a_status'], $x['al_recommending'], $x['r']), array('R-ATReview', 'Zzq Othereco', 'Pending'), 'R8 ... new Recommending AT, step Pending, still R-ATReview');
  t_eq($logs($a1, 'RecoAT Transfer %'), array('RecoAT Transfer from Zzq Recoteacher to Zzq Othereco (Comment: वे इस विद्यार्थी को जानते हैं) (by email link)'), 'R9 ... logged, comment unchanged');
  t_eq($sent($p['cap']), array('r-teacher:' . $lid('Recommending Review'), 'applicant:' . $lid('Recommending AT Changed')), 'R10 ... review request to the new teacher, letter to the student');
  $p = $page('review-lc.php', array('t' => 'r', 'authcode' => 'zzqRECO' . $a1, 'stage' => '1'));
  t_ok(strpos($text($p['html']), 'This review link is no longer valid') !== FALSE, 'R11 the former teacher\'s link no longer works');
  // the old choices still work
  $a2 = $new('R-ATReview', 'Zzq Recoteacher', 'Pending', '', 'Pending');
  $p = $page('review-lc.php', array('t' => 'r'), array('authcode' => 'zzqRECO' . $a2, 'stage' => '2', 'status' => 'Approved', 'areat' => 'Zzq Areateacher', 'comments' => 'Fine'));
  $x = $row($a2);
  t_eq(array($x['a_status'], $x['r'], $x['al_area_at']), array('A-ATReview', 'Approved', 'Zzq Areateacher'), 'R12 Approve on the reco link: still works (A-ATReview, Area AT set)');
  $a3 = $new('R-ATReview', 'Zzq Recoteacher', 'Pending', '', 'Pending');
  $p = $page('review-lc.php', array('t' => 'r'), array('authcode' => 'zzqRECO' . $a3, 'stage' => '2', 'status' => 'Transfer', 'comments' => 'Does not know'));
  t_eq(array($row($a3)['a_status'], $row($a3)['r']), array('R-ATTransfer', 'Transfer to Registrar'), 'R13 Transfer to Registrar: still works');

  // ===== review-lc.php: Area AT link
  $a4 = $new('A-ATReview', 'Zzq Recoteacher', 'Approved', 'Zzq Areateacher', 'Pending');
  $p = $page('review-lc.php', array('t' => 'a', 'authcode' => 'zzqAREA' . $a4, 'stage' => '1'));
  t_eq($radios($p['html']), array('Rejected', 'Approved', 'TransferArea', 'SendBack'), 'R14 area link: Reject / Approve / Transfer to another Area AT / Send back to Recommending AT (no Transfer to Registrar)');
  $list = $select($p['html'], 'transfer_teacher');
  t_ok(is_array($list) && in_array('Zzq Otherarea', $list) && !in_array('Zzq Notarea', $list) && !in_array('Zzq Areateacher', $list),
    'R15 ... its teacher list: CAT / Full-T / LC Area teachers, not the present one');
  $p = $page('review-lc.php', array('t' => 'a'), array('authcode' => 'zzqAREA' . $a4, 'stage' => '2', 'status' => 'TransferArea', 'transfer_teacher' => 'Zzq Otherarea', 'comments' => 'On leave'));
  t_ok(strpos($text($p['html']), 'Thank you. Sent to Zzq Otherarea for the Area AT review.') !== FALSE, 'R16 transfer to another Area AT: done');
  $x = $row($a4);
  t_eq(array($x['a_status'], $x['al_area_at'], $x['ar']), array('A-ATReview', 'Zzq Otherarea', 'Pending'), 'R17 ... new Area AT, step Pending, still A-ATReview');
  t_eq($sent($p['cap']), array('a-teacher:' . $lid('Area Teacher Review'), 'applicant:' . $lid('Area AT Changed')), 'R18 ... review request to the new Area AT, letter to the student');
  $p = $page('review-lc.php', array('t' => 'a'), array('authcode' => 'zzqAREA' . $a4, 'stage' => '2', 'status' => 'Approved', 'comments' => 'late'));
  t_ok(strpos($text($p['html']), 'This review link is no longer valid') !== FALSE && $row($a4)['ar'] == 'Pending', 'R19 the former Area AT\'s link no longer works');
  $a5 = $new('A-ATReview', 'Zzq Recoteacher', 'Approved', 'Zzq Areateacher', 'Pending');
  $p = $page('review-lc.php', array('t' => 'a'), array('authcode' => 'zzqAREA' . $a5, 'stage' => '2', 'status' => 'Approved', 'comments' => 'ok'));
  t_eq($row($a5)['a_status'], 'Received', 'R20 Approve on the area link: still works');

  // ===== review-lc.php, Area AT link: the Recommending AT's name before the comment (1 Dec 2026)
  $area = function ($over, $course = NULL) use ($new, $page) {
    $id = $new('A-ATReview', 'Zzq Recoteacher', 'Approved', 'Zzq Areateacher', 'Pending');
    if ($over) db_update('dh_applicant_lc')->fields($over)->condition('al_applicant', $id)->execute();
    if ($course) db_update('dh_applicant')->fields($course)->condition('a_id', $id)->execute();
    $x = db_query("select al_area_auth from dh_applicant_lc where al_applicant = :a", array(':a' => $id))->fetchField();
    return $page('review-lc.php', array('t' => 'a', 'authcode' => $x, 'stage' => '1'));
  };
  $p = $area(array('al_recommending_comments' => 'Knows the student well.'));
  t_ok(strpos($text($p['html']), 'Recommending AT: Zzq Recoteacher Comments: Knows the student well. Click on one of the below option') !== FALSE,
    'R21 area link: the name, then the comment, then the choices');
  t_ok(strpos($text($p['html']), 'Recommending AT Comments') === FALSE, 'R22 ... no second heading without a name');
  foreach (array('R23 no comment' => '', 'R24 only spaces' => "  \n ", 'R25 never set' => NULL) as $l => $cm) {
    $p = $area(array('al_recommending_comments' => $cm));
    t_ok(strpos($text($p['html']), 'Recommending AT: Zzq Recoteacher No comments given Click on one of') !== FALSE, "$l: the name and \"No comments given\"");
  }
  $p = $area(array('al_recommending_comments' => "First line\nSecond line"));
  t_ok(preg_match('/First line\s*<br ?\/?>\s*Second line/', $p['html']) === 1, 'R26 line breaks in the comment are kept');
  $p = $area(array('al_recommending_comments' => 'Sits & serves <b>often</b><script>zzq()</script> "yes"'));
  t_ok(strpos($p['html'], '<script>zzq') === FALSE && strpos($p['html'], '<b>often') === FALSE && strpos($text($p['html']), 'Comments: Sits & serves <b>often</b><script>zzq()</script> "yes"') !== FALSE,
    'R27 HTML in the comment is shown as text, & and quotes as typed');
  $p = $area(array('al_recommending_comments' => "Se\xc3\xb1ora sits daily"));
  t_ok(strpos($p['html'], 'ora sits daily') !== FALSE, 'R28 a letter outside English never empties the comment');
  $p = $area(array('al_recommending_comments' => 'Approved by user "abc" on behalf of "Zzq Recoteacher" with comment: fine'));
  t_ok(strpos($text($p['html']), 'Recommending AT: Zzq Recoteacher Comments: Approved by user "abc" on behalf of "Zzq Recoteacher" with comment: fine') !== FALSE, 'R29 decided by someone else: the note stays in the comment');
  $p = $area(array('al_recommending' => "Zzq D'Reco <i>x</i>", 'al_recommending_comments' => 'ok'));
  t_ok(strpos($p['html'], '<i>x') === FALSE && strpos($text($p['html']), "Recommending AT: Zzq D'Reco <i>x</i> Comments: ok") !== FALSE, 'R30 the name is shown as text, with its apostrophe');
  $p = $area(array('al_recommending' => '', 'al_recommending_comments' => 'ok'));
  t_ok(strpos($text($p['html']), 'Recommending AT: name not given Comments: ok') !== FALSE, 'R31 no name saved: said so');
  $p = $area(array('al_recommending_approved' => 'Pending', 'al_recommending_comments' => 'From the former teacher'));
  t_ok(strpos($text($p['html']), 'Recommending AT Comments From the former teacher') !== FALSE && strpos($text($p['html']), 'Recommending AT: Zzq') === FALSE,
    'R32 step not approved: a left-over comment is never put next to the present teacher\'s name');
  $a9 = $new('R-ATReview', 'Zzq Recoteacher', 'Pending', '', 'Pending');
  $p = $page('review-lc.php', array('t' => 'r', 'authcode' => 'zzqRECO' . $a9, 'stage' => '1'));
  t_ok(strpos($text($p['html']), 'Recommending AT:') === FALSE && strpos($text($p['html']), 'No comments given') === FALSE && count($radios($p['html'])) === 4, 'R33 the Recommending AT\'s own link: no such block, as before');
  $lc2 = $made['course'][] = t_make_course(array('c_center' => $cen, 'c_course_type' => $LC, 'c_description' => 'Zzq <u>Course</u> & more', 'c_start' => date('Y-m-d', strtotime('+20 days')),
    'c_end' => date('Y-m-d', strtotime('+65 days')), 'c_processed' => 0, 'c_finalize_mail' => 0));
  $p = $area(array(), array('a_course' => $lc2, 'a_f_name' => 'Zzq<s>one</s>', 'a_m_name' => '', 'a_l_name' => "O'Two", 'a_city_str' => 'Zzq <em>City</em>'));
  $t = $text($p['html']);
  t_ok(strpos($p['html'], '<s>one') === FALSE && strpos($p['html'], '<em>City') === FALSE && strpos($p['html'], '<u>Course') === FALSE
    && strpos($t, 'Zzq<s>one</s>') !== FALSE && strpos($t, "O'Two") !== FALSE && strpos($t, 'Zzq <em>City</em>') !== FALSE && strpos($t, 'Zzq <u>Course</u> & more') !== FALSE,
    'R34 the applicant\'s name and city and the course name are shown as text');
  t_ok(strpos($p['html'], '<b style="color:green;">SITTING</b>') !== FALSE, 'R35 ... Sitting / Serving keeps its colour');

  // ===== review-lc.php, Area AT link: send back to the Recommending AT (12 Dec 2026)
  $a10 = $new('A-ATReview', 'Zzq Recoteacher', 'Approved', 'Zzq Areateacher', 'Pending');
  $p = $page('review-lc.php', array('t' => 'a', 'authcode' => 'zzqAREA' . $a10, 'stage' => '1'));
  t_ok(strpos($text($p['html']), 'Send back to Recommending AT') !== FALSE, 'R36 the area link names the new choice in words');
  $p = $page('review-lc.php', array('t' => 'a'), array('authcode' => 'zzqAREA' . $a10, 'stage' => '2', 'status' => 'SendBack', 'comments' => '  '));
  t_ok(strpos($text($p['html']), 'Please write why you are sending it back. Nothing was changed.') !== FALSE, 'R37 send back without a reason: refused');
  t_eq(array($row($a10)['a_status'], count($p['calls'])), array('A-ATReview', 0), 'R38 ... nothing changed, DIPI not called');
  $p = $page('review-lc.php', array('t' => 'a'), array('authcode' => 'zzqAREA' . $a10, 'stage' => '2', 'status' => 'SendBack', 'comments' => "Please check the gap\nbetween the courses"));
  t_ok(strpos($text($p['html']), 'Thank you. Sent back to Zzq Recoteacher for the Recommending AT review.') !== FALSE, 'R39 send back with a reason: done');
  $x = $row($a10);
  t_eq(array($x['a_status'], $x['r'], $x['al_area_at']), array('R-ATReview', 'Pending', NULL), 'R40 ... with the Recommending AT again, Area AT cleared');
  t_eq($sent($p['cap']), array('r-teacher:' . $lid('Recommending Review'), 'applicant:' . $lid('Area AT Sent Back')), 'R41 ... review email to the Recommending AT, letter to the student');
  $p = $page('review-lc.php', array('t' => 'a', 'authcode' => 'zzqAREA' . $a10, 'stage' => '1'));
  t_ok(strpos($text($p['html']), 'This review link is no longer valid') !== FALSE, 'R42 the Area AT\'s old link no longer works');
  $p = $page('review-lc.php', array('t' => 'r', 'authcode' => $x['ra'], 'stage' => '1'));
  t_ok(strpos($text($p['html']), 'Area AT Comments Sent back by Area AT "Zzq Areateacher": Please check the gap between the courses Click on one of the below option') !== FALSE,
    'R43 the Recommending AT\'s link works again and shows why it came back');
  t_ok(preg_match('/Please check the gap\s*<br ?\/?>\s*between the courses/', $p['html']) === 1, 'R44 ... with its line breaks');
  t_eq($radios($p['html']), array('Rejected', 'Approved', 'Transfer', 'TransferReco'), 'R45 ... and the usual choices');
  $p = $page('review-lc.php', array('t' => 'r', 'authcode' => 'zzqRECO' . $a9, 'stage' => '1'));
  t_ok(strpos($text($p['html']), 'Area AT Comments') === FALSE, 'R46 a first review (never sent back): no Area AT block');
  $a11 = $new('A-ATReview', 'Zzq Areateacher', 'Approved', 'Zzq Areateacher', 'Pending');
  $p = $page('review-lc.php', array('t' => 'a', 'authcode' => 'zzqAREA' . $a11, 'stage' => '1'));
  t_eq($radios($p['html']), array('Rejected', 'Approved', 'TransferArea'), 'R47 the same teacher did both reviews: no "send back"');
  $p = $page('review-lc.php', array('t' => 'a'), array('authcode' => 'zzqAREA' . $a11, 'stage' => '2', 'status' => 'SendBack', 'comments' => 'x'));
  t_eq(array($row($a11)['a_status'], count($p['calls'])), array('A-ATReview', 0), 'R48 ... and a hand-made post of it changes nothing');

  // ===== choose-teacher.php
  $gone = 'This link cannot be used any more. A teacher may already have been chosen with it, or your application has moved on from this step. If you need help, please contact the centre.';
  $a6 = $new('R-ATTransfer', 'Zzq Recoteacher', 'Transfer to Registrar', '', 'Pending', 'zzqCHOOSEaaaaaaaaaaa6');
  $p = $page('choose-teacher.php', array('c' => 'zzqCHOOSEaaaaaaaaaaa6'));
  $list = $select($p['html'], 'teacher');
  t_ok(is_array($list) && in_array('Zzq Othereco', $list) && !in_array('Zzq Recoteacher', $list) && !in_array('Zzq Noemail', $list),
    'C1 choose page: Active teachers with an email, not the one it came back from');
  $p = $page('choose-teacher.php', array('c' => 'zzqCHOOSEaaaaaaaaaaa6'), array('teacher' => 'Zzq Noemail'));
  t_ok(strpos($text($p['html']), 'Please choose a teacher from the list.') !== FALSE && $row($a6)['al_recommending'] == 'Zzq Recoteacher', 'C2 a teacher not in the list: refused');
  $p = $page('choose-teacher.php', array('c' => 'zzqCHOOSEaaaaaaaaaaa6'), array('teacher' => 'Zzq Othereco'));
  t_ok(strpos($text($p['html']), 'Thank you. Your application has been sent to Zzq Othereco for review.') !== FALSE, 'C3 choosing a teacher: done');
  $x = $row($a6);
  t_eq(array($x['a_status'], $x['al_recommending'], $x['r'], $x['ca']), array('R-ATReview', 'Zzq Othereco', 'Pending', NULL), 'C4 ... R-ATReview with the new teacher; code used up');
  $p = $page('choose-teacher.php', array('c' => 'zzqCHOOSEaaaaaaaaaaa6'));
  t_eq($text(preg_replace('/^.*<p class="message">(.*?)<\/p>.*$/s', '$1', $p['html'])), $gone, 'C5 the same link again: the clear "cannot be used any more" message');
  $a7 = $new('R-ATTransfer', 'Zzq Recoteacher', 'Transfer to Registrar', '', 'Pending', 'zzqCHOOSEbbbbbbbbbbb7');
  db_update('dh_applicant')->fields(array('a_status' => 'Cancelled', 'a_updated_by' => 15))->condition('a_id', $a7)->execute();
  $p = $page('choose-teacher.php', array('c' => 'zzqCHOOSEbbbbbbbbbbb7'));
  t_ok(strpos($text($p['html']), $gone) !== FALSE, 'C6 the application moved on (Cancelled): the same clear message');
  db_update('dh_applicant')->fields(array('a_status' => 'R-ATTransfer', 'a_updated_by' => 15))->condition('a_id', $a7)->execute();
  $p = $page('choose-teacher.php', array('c' => 'zzqCHOOSEbbbbbbbbbbb7'));
  t_ok(strpos($text($p['html']), $gone) !== FALSE, 'C7 ... and it stays dead when the application comes back to R-ATTransfer (only a new letter brings a new link)');
  $a8 = $new('A-ATReview', 'Zzq Recoteacher', 'Approved', 'Zzq Areateacher', 'Pending', 'zzqCHOOSEccccccccccc8');
  $p = $page('choose-teacher.php', array('c' => 'zzqCHOOSEccccccccccc8'));
  t_ok(strpos($text($p['html']), 'Your application is not waiting for a new teacher, so this link cannot be used now.') !== FALSE, 'C8 an old code from before the change, application not in R-ATTransfer: refused');
  $p = $page('choose-teacher.php', array('c' => 'zzqCHOOSEccccccccccc8'), array('teacher' => 'Zzq Othereco'));
  t_eq(array($row($a8)['al_recommending'], count($p['calls'])), array('Zzq Recoteacher', 0), 'C9 ... a post with it changes nothing');
  $p = $page('choose-teacher.php', array('c' => 'zzqUNKNOWNcode000000'));
  t_ok(strpos($text($p['html']), $gone) !== FALSE, 'C10 an unknown code: the clear message');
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
  shell_exec('rm -rf ' . escapeshellarg($H));
  echo '  cleanup: ' . count($made['app']) . ' made-up applicants, ' . count($made['teacher']) . " teachers, temporary folder\n";
}
t_ok((int) db_query("select count(*) from dh_applicant where a_email = 'zzqtest-ap@example.invalid'")->fetchField() === 0
  && (int) db_query("select count(*) from dh_teacher where t_code like 'ZZQ_'")->fetchField() === 0
  && (int) db_query("select count(*) from dh_center where c_name like 'Zzqtest Centre%'")->fetchField() === 0 && !is_dir($H), 'X1 nothing left behind');
t_done();
