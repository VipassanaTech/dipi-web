<?php
// Transfer and Add (search-result actions), owner 28 Dec 2026 ("a, b, c, d looks good"):
// A. One course list for every centre in the popup: not deleted, not cancelled, not finalized, started at most
//    2 months ago or later; courses already started or ended say so. (Before: another centre showed only courses
//    starting today or later, so a running course there could not be chosen.)
// B. The Transfer save step: needs the Transfer permission, a per-login token, takes the centre from the course,
//    and a centre removed from a login no longer counts.
// C. Add: the popup lists only centres the login can Add to; the Add page fixes a centre that does not match the
//    course; Day Zero User / Edit Application logins can load their own centres' course lists.
// D. "Already in this course" warning (same email or mobile, and same first name or date of birth; Cancelled,
//    Duplicate, Rejected and Regret do not count): Transfer asks before moving, the Add page shows a warning.
// Made-up data only, all rolled back; no email is sent (captured).
// Run from the Drupal root: php7.4 sites/all/modules/dh_manageapp/tests/test-transfer-add-rules.php
require __DIR__ . '/lib.php';

// A made-up login with one role and these centres ($removed: centres taken away from it). Returns the uid.
function t_xfer_user($role, $centres, $removed = array())
{
	$roles = array(DRUPAL_AUTHENTICATED_RID => 'authenticated user');
	if ($role) {
		$rid = db_query("select rid from role where name = :n", array(':n' => $role))->fetchField();
		$roles[$rid] = $role;
	}
	$u = user_save(drupal_anonymous_user(), array('name' => 'zzq-xfer-' . mt_rand(100000, 999999), 'mail' => 'zzq-xfer@example.invalid', 'status' => 1, 'roles' => $roles));
	$cols = array_flip(db_query("desc dh_user_center")->fetchCol());
	foreach (array_fill_keys($centres, 0) + array_fill_keys($removed, 1) as $c => $del)
		db_insert('dh_user_center')->fields(array_intersect_key(array('uc_user' => $u->uid, 'uc_center' => $c, 'uc_deleted' => $del, 'uc_created_by' => 1,
			'uc_updated_by' => 1, 'uc_created' => date('Y-m-d H:i:s'), 'uc_updated' => date('Y-m-d H:i:s')), $cols))->execute();
	return $u->uid;
}
function t_xfer_as($uid)
{
	$GLOBALS['user'] = user_load($uid, TRUE);
	drupal_static_reset('user_access');
}
function t_xfer_ids($list) { return array_map('intval', array_column($list, 'id')); }

$saved_user = $GLOBALS['user'];
t_in_txn(function () {
	$d = function ($n) { return date('Y-m-d', strtotime("$n days")); };
	$a = t_make_centre();
	$b = t_make_centre();
	$c = t_make_centre();
	// Made-up courses are 10-Day unless said (t_make_course copies the newest course, which may be the long course made below).
	$ten = db_query("select td_id from dh_type_detail where td_type = 'COURSE-TYPE' and td_key = '10-Day' limit 1")->fetchField();
	$k = function ($centre, $start, $end, $over = array()) use ($ten) { return t_make_course(array_merge(array('c_center' => $centre, 'c_combined_seat_course' => 0, 'c_course_type' => $ten,
		'c_start' => $start, 'c_end' => $end, 'c_name' => 'ZZQ ' . mt_rand(100000, 999999)), $over)); };

	echo "A. Course list\n";
	$future = $k($b, $d(20), $d(30));
	$day0 = $k($b, $d(0), $d(10));
	$running = $k($b, $d(-2), $d(9));
	$ended = $k($b, $d(-12), $d(-2));
	$fin = $k($b, $d(-3), $d(8), array('c_finalized' => 1));
	$del = $k($b, $d(5), $d(15), array('c_deleted' => 1));
	$canc = $k($b, $d(6), $d(16), array('c_cancelled' => 1));
	$old = $k($b, date('Y-m-d', strtotime('-3 month')), date('Y-m-d', strtotime('-3 month +10 days')));
	$canc_null = $k($b, $d(7), $d(17), array('c_cancelled' => NULL));
	$list = dh_xfer_target_courses((string) $b);
	$ids = t_xfer_ids($list);
	t_eq($ids, array($ended, $running, $day0, $canc_null, $future), 'listed: ended (not finalized), running, Day 0, future (cancelled left empty counts as not cancelled); in start order');
	foreach (array('finalized' => $fin, 'deleted' => $del, 'cancelled' => $canc, 'started more than 2 months ago' => $old) as $label => $id)
		t_ok(!in_array($id, $ids), "not listed: $label");
	$names = array_column($list, 'name', 'id');
	$cn = function ($id) { return db_query("select c_name from dh_course where c_id = :c", array(':c' => $id))->fetchField(); };
	t_eq($names[$running], $cn($running) . ' (started)', 'running course says "(started)"');
	t_eq($names[$ended], $cn($ended) . ' (ended)', 'ended course says "(ended)"');
	t_eq($names[$day0], $cn($day0), 'Day 0 course: name only');
	t_eq($names[$future], $cn($future), 'future course: name only');
	t_eq(array_keys($list[0]), array('name', 'id'), 'same shape as before (name, id)');
	$ok = TRUE;
	try {
		t_eq(dh_xfer_target_courses("$b or 1=1"), array(), 'database text after the number: empty list');
		t_eq(dh_xfer_target_courses(''), array(), 'nothing: empty list');
		t_eq(dh_xfer_target_courses(array($b)), array(), 'not text: empty list');
	}
	catch (Throwable $e) { $ok = FALSE; }
	t_ok($ok, 'no database error from any of these');
	$src_s = file_get_contents(__DIR__ . '/../inc/search.inc');
	$src_m = file_get_contents(__DIR__ . '/../dh_manageapp.module');
	t_ok(strpos($src_s, 'dh_xfer_target_courses($centre)') !== FALSE && strpos($src_s, 'c_start >= \'$today\' and c_deleted=0 and c_finalized = 0') === FALSE,
		'the list on opening the popup uses the same rule');
	preg_match('/function _get_courses\(.*?\n}\n/s', $src_m, $m);
	t_ok(!empty($m[0]) && strpos($m[0], 'dh_xfer_may_list(') !== FALSE && strpos($m[0], 'dh_xfer_target_courses(') !== FALSE,
		'the list after picking a centre uses the same rule, only for centres the login may use');

	echo "B. Transfer save step\n";
	$menu = dh_manageapp_menu();
	t_eq($menu['move-to-course/%app_id/%course_id/%centre_id']['access arguments'], array('transfer course'), 'needs the Transfer permission (was: access course)');
	t_ok(dh_xfer_token_ok(dh_xfer_token()), 'the page token is accepted');
	t_ok(!dh_xfer_token_ok('') && !dh_xfer_token_ok('abc') && !dh_xfer_token_ok(array()), 'no token or a wrong one: refused');
	preg_match('/function _move_to_centre_course\(\).*?\n}\n/s', $src_m, $m);
	$body = empty($m[0]) ? '' : $m[0];
	$p_tok = strpos($body, 'dh_xfer_token_ok(');
	$p_move = strpos($body, 'dh_xfer_move(');
	t_ok($p_tok !== FALSE && $p_move !== FALSE && $p_tok < $p_move, 'the save step checks the token before moving');
	t_ok(strpos($body, 'arg(3)') === FALSE, 'the centre number in the address is not used');
	t_ok(preg_match('/move-to-course\/.*\{\s*c: c, t: xferToken/s', $src_s) === 1, 'the popup sends the token');

	$GLOBALS['dh_letter_capture'] = array();
	$ka = $k($a, $d(10), $d(20));
	$kb = $k($b, $d(10), $d(20));
	$kc = $k($c, $d(10), $d(20));
	$ka2 = $k($a, $d(25), $d(35));
	$app = t_make_applicant($ka, array('a_attended' => 0, 'a_status' => 'Confirmed', 'a_conf_no' => 'M12', 'a_f_name' => 'Zzqmove', 'a_email' => 'mover@example.invalid'));
	$deo = t_xfer_user('Data Entry Operator', array($a, $b), array($c));
	t_xfer_as($deo);
	t_ok(user_access('transfer course') && !user_access('access other center courses'), '(Data Entry Operator: Transfer, own centres only)');
	t_eq(array_map('intval', array_keys(dh_xfer_transfer_centres())), array_map('intval', array_keys(db_query("select c_id, c_name from dh_center where c_id in ($a, $b) order by c_name")->fetchAllKeyed())),
		'Transfer centres: own centres A and B; removed centre C not included');
	$r = dh_xfer_move($app, $kc, '', TRUE);
	t_eq(array($r['status'], $r['msg']), array('Failed', 'No access to other centre'), 'to a removed centre: refused');
	t_eq((int) db_query("select a_course from dh_applicant where a_id = :a", array(':a' => $app))->fetchField(), $ka, 'application not moved');
	$r = dh_xfer_move($app, $ka, '', TRUE);
	t_eq($r['status'], 'Failed', 'to the same course: refused');
	$lc_type = db_query("select td_id from dh_type_detail where td_type = 'COURSE-TYPE' and td_val3 = 'LC' limit 1")->fetchField();
	$klc = $k($b, $d(10), $d(40), array('c_course_type' => $lc_type));
	$r = dh_xfer_move($app, $klc, '', TRUE);
	t_eq(array($r['status'], $r['msg']), array('Failed', 'Can not transfer application to LC'), 'to a long course: refused (as before)');
	$r = dh_xfer_move($app, $kb, 'wrong centre', TRUE);
	t_eq($r['status'], 'OK', 'to another own centre: done');
	$row = db_query("select a_center, a_course, a_status, a_conf_no, a_transferred_course, a_updated_by from dh_applicant where a_id = :a", array(':a' => $app))->fetchAssoc();
	t_eq(array((int) $row['a_center'], (int) $row['a_course']), array($b, $kb), 'centre taken from the course');
	t_eq(array($row['a_status'], $row['a_conf_no'], (int) $row['a_transferred_course'], (int) $row['a_updated_by']), array('Received', '', $ka, $deo),
		'as before: Received, confirmation number cleared, old course kept, changed by this login');
	t_eq((int) db_query("select count(*) from dh_log where l_identifier = :a and l_msg like 'Transferred from % (wrong centre)'", array(':a' => $app))->fetchField(), 1, 'as before: "Transferred from ... (comment)" in the activity');
	t_eq(count($GLOBALS['dh_letter_capture']), 1, 'as before: the transfer email (captured, not sent)');
	t_ok(strpos((new ReflectionFunction('dh_xfer_move'))->getFileName(), 'transfer-add.inc') !== FALSE && (new ReflectionFunction('dh_xfer_move'))->getNumberOfParameters() == 4,
		'the move takes application, course, comment, "continue anyway" - no centre number');

	echo "C. Add\n";
	$ca = t_xfer_user('Centre Admin', array($a));
	t_xfer_as($ca);
	t_ok(user_access('access other center courses') && !user_access('access all centres'), '(Centre Admin: Transfer anywhere, Add own centres)');
	t_ok(count(dh_xfer_transfer_centres()) > 3 && isset(dh_xfer_transfer_centres()[$c]), 'Transfer centres: every centre');
	t_eq(array_map('intval', array_keys(dh_xfer_add_centres())), array($a), 'Add centres: only own centre');
	t_ok(dh_xfer_may_list((string) $c) && dh_xfer_may_list((string) $a), 'course lists: any centre (Transfer anywhere)');
	t_ok(preg_match('/action == "Add" \? centresAdd : centres/', $src_s) === 1, 'the Add popup lists only the Add centres');
	t_xfer_as($deo);
	t_ok(dh_xfer_may_list((string) $a) && !dh_xfer_may_list((string) $c) && !dh_xfer_may_list("$a or 1=1"), 'Data Entry Operator: own centres\' course lists only (removed centre: no)');
	$dz = t_xfer_user('Day Zero User', array($a, $b));
	t_xfer_as($dz);
	t_ok(!user_access('transfer course') && user_access('add application'), '(Day Zero User: Add, no Transfer)');
	t_ok(dh_xfer_may_list_access(), 'Day Zero User may load course lists (was: Transfer permission only)');
	t_ok(dh_xfer_may_list((string) $b) && !dh_xfer_may_list((string) $c), 'Day Zero User: own centres only');
	t_eq($menu['get-courses/%']['access callback'], 'dh_xfer_may_list_access', 'the course-list address uses this check');
	$vo = t_xfer_user('View Only', array($a));
	t_xfer_as($vo);
	t_ok(!dh_xfer_may_list_access(), 'View Only: no course lists');
	t_eq(dh_xfer_add_redirect($a, $ka2), NULL, 'Add page: course of that centre - stays');
	t_eq(dh_xfer_add_redirect($b, $ka2), "app/add/$a/$ka2", 'Add page: course of another centre - goes to the course\'s own centre');
	t_eq(dh_xfer_add_redirect($a, 999999999), NULL, 'Add page: unknown course - nothing (the page refuses it anyway)');
	t_ok(dh_xfer_course_in_centre($ka2, $a) && !dh_xfer_course_in_centre($ka2, $b), 'save check: course must belong to the centre');
	$src_z = file_get_contents(__DIR__ . '/../inc/zero-day.inc');
	$src_a = file_get_contents(__DIR__ . '/../inc/application.inc');
	t_ok(strpos($src_z, 'dh_xfer_add_redirect(') !== FALSE, 'the Add page uses the centre fix');
	t_ok(strpos($src_a, 'dh_xfer_course_in_centre(') !== FALSE, 'saving an Add checks the course belongs to the centre');

	echo "D. Already in this course\n";
	t_xfer_as(1);
	$kd = $k($a, $d(15), $d(25));
	$src_app = t_make_applicant($ka2, array('a_attended' => 0, 'a_f_name' => 'Ramesh Kumar', 'a_dob' => '1990-05-06', 'a_email' => 'Fam@Example.invalid', 'a_phone_mobile' => '+91 98765 43210'));
	$same_email_name = t_make_applicant($kd, array('a_attended' => 0, 'a_status' => 'Received', 'a_f_name' => 'ramesh', 'a_l_name' => 'K', 'a_email' => 'fam@example.invalid'));
	$same_mobile_dob = t_make_applicant($kd, array('a_attended' => 0, 'a_status' => 'Left', 'a_f_name' => 'R.', 'a_dob' => '1990-05-06', 'a_phone_mobile' => '09876543210'));
	$family = t_make_applicant($kd, array('a_attended' => 0, 'a_status' => 'Confirmed', 'a_f_name' => 'Sita', 'a_dob' => '1992-01-01', 'a_email' => 'fam@example.invalid', 'a_phone_mobile' => '9876543210'));
	$dead = array();
	foreach (array('Cancelled', 'Duplicate', 'Rejected', 'Regret') as $st)
		$dead[] = t_make_applicant($kd, array('a_attended' => 0, 'a_status' => $st, 'a_f_name' => 'Ramesh', 'a_email' => 'fam@example.invalid'));
	$other = t_make_applicant($kd, array('a_attended' => 0, 'a_f_name' => 'Ramesh', 'a_email' => 'someone@example.invalid', 'a_phone_mobile' => '9000000000'));
	$m = dh_xfer_duplicates($src_app, $kd);
	t_eq(array_column($m, 'id'), array($same_email_name, $same_mobile_dob), 'found: same email + first name; same mobile (other format) + date of birth');
	t_ok(!in_array($family, array_column($m, 'id')), 'not found: same email and mobile but other first name and date of birth (family)');
	t_ok(!array_intersect($dead, array_column($m, 'id')), 'not found: Cancelled, Duplicate, Rejected, Regret');
	t_ok(!in_array($other, array_column($m, 'id')), 'not found: same name, other contact');
	t_eq($m[1]['status'], 'Left', 'Left counts as in the course');
	t_eq(array_keys($m[0]), array('id', 'name', 'status'), 'each: id, name, status');
	$nocontact = t_make_applicant($ka2, array('a_attended' => 0, 'a_f_name' => 'Ramesh', 'a_email' => '', 'a_phone_mobile' => ''));
	t_eq(dh_xfer_duplicates($nocontact, $kd), array(), 'no email and no mobile: nothing to compare');
	t_eq(count(dh_xfer_duplicates($src_app, $ka2)), 1, 'Add into its own course: the application itself counts');
	$r = dh_xfer_move($src_app, $kd, '', FALSE);
	t_eq(array($r['status'], array_column($r['matches'], 'id')), array('Duplicate', array($same_email_name, $same_mobile_dob)), 'Transfer: asks first, nothing moved yet');
	t_eq((int) db_query("select a_course from dh_applicant where a_id = :a", array(':a' => $src_app))->fetchField(), $ka2, '(still in its course)');
	$r = dh_xfer_move($src_app, $kd, '', TRUE);
	t_eq($r['status'], 'OK', 'Transfer: "continue anyway" moves it');
	t_ok(strpos($src_s, 'json.status == "Duplicate"') !== FALSE && strpos($src_s, 'doMove(1)') !== FALSE, 'the popup asks and can continue anyway');
	$txt = dh_xfer_dup_text(array(array('id' => 1, 'name' => 'A <b>B</b>', 'status' => 'Confirmed')));
	t_ok(strpos($txt, 'A &lt;b&gt;B&lt;/b&gt; (Confirmed)') !== FALSE && strpos($txt, '<b>B</b>') === FALSE, 'warning text: name and status, made safe for the page');
	t_ok(strpos($src_z, 'dh_xfer_duplicates(') !== FALSE && strpos($src_z, 'dh_xfer_dup_text(') !== FALSE, 'the Add page shows the warning');
	unset($GLOBALS['dh_letter_capture']);
});
$GLOBALS['user'] = $saved_user;
drupal_static_reset('user_access');

echo "Other\n";
$src_s = file_get_contents(__DIR__ . '/../inc/search.inc');
t_ok(strpos($src_s, "uc_user='\".\$user->uid.\" and uc_deleted=0'") === FALSE, 'the broken centre-list query is gone (popup and search form)');
t_ok(preg_match('/on\("change", "#centre-select", function\(\)\{.{0,700}?Loading.{0,400}?getJSON\( "\/get-courses\//s', $src_s) === 1,'picking a centre empties the course list at once (no old courses to pick)');
t_done();
