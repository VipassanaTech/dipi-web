<?php
/**
 * Transfer and Add: the search-result actions that move an application to another course (Transfer) or make a
 * new application from it (Add). Owner 28 Dec 2026.
 *
 * - Which courses the popup offers (dh_xfer_target_courses): the same rule for every centre - not deleted, not
 *   cancelled, not finalized, started at most 2 months ago or later. Courses already started or ended say so.
 * - Which centres: Transfer - every centre for logins with 'access other center courses' (or 'access all
 *   centres'), else the login's own centres; Add - every centre only with 'access all centres', else own centres.
 *   Own centres = dh_user_center rows not removed (uc_deleted = 0).
 * - The Transfer save step (dh_xfer_move, called by _move_to_centre_course in the .module): needs the Transfer
 *   permission and the page token; the centre always comes from the course.
 * - "Already in this course" (dh_xfer_duplicates): same email or mobile, and same first name or date of birth,
 *   in an application that is not Cancelled, Duplicate, Rejected or Regret. Transfer asks first; the Add page
 *   shows a warning.
 * Tested by tests/test-transfer-add-rules.php.
 */

/* Statuses that do not count as being in a course, for the "already in this course" warning (compared lower case). */
function dh_xfer_dead_statuses()
{
	return array('cancelled', 'duplicate', 'rejected', 'regret');
}

/**
 * The courses a Transfer or Add may go to at $centre, in start order: array of array('name' => ..., 'id' => ...).
 * A course already started gets " (started)" after its name, one already over " (ended)". Anything but a plain
 * centre number gives an empty list.
 */
function dh_xfer_target_courses($centre)
{
	if (!is_scalar($centre) || !ctype_digit((string) $centre))
		return array();
	$today = date('Y-m-d');
	$out = array();
	$rows = db_query("select c_id, c_name, c_start, c_end from dh_course where c_center = :c and c_deleted = 0 and ifnull(c_cancelled, 0) = 0
		and c_finalized = 0 and c_start >= :from order by c_start, c_id", array(':c' => (int) $centre, ':from' => date('Y-m-d', strtotime('-2 month'))));
	foreach ($rows as $r)
	{
		$name = $r->c_name;
		if ($today > substr($r->c_end, 0, 10))
			$name .= ' (ended)';
		elseif ($today > substr($r->c_start, 0, 10))
			$name .= ' (started)';
		$out[] = array('name' => $name, 'id' => $r->c_id);
	}
	return $out;
}

/* The login's own centres (not removed), c_id => c_name, by name. */
function dh_xfer_own_centres($uid)
{
	return db_query("select c.c_id, c.c_name from dh_center c join dh_user_center uc on uc.uc_center = c.c_id
		where uc.uc_user = :u and uc.uc_deleted = 0 and c.c_id <> 0 group by c.c_id, c.c_name order by c.c_name", array(':u' => (int) $uid))->fetchAllKeyed();
}

/* Every centre (not the creation template, centre 0), c_id => c_name, by name. */
function dh_xfer_all_centres()
{
	return db_query("select c_id, c_name from dh_center where c_id <> 0 order by c_name")->fetchAllKeyed();
}

/* Centres the current login may Transfer an application to. */
function dh_xfer_transfer_centres()
{
	global $user;
	if (user_access('access other center courses') || user_access('access all centres'))
		return dh_xfer_all_centres();
	return dh_xfer_own_centres($user->uid);
}

/* Centres the current login may Add an application to. */
function dh_xfer_add_centres()
{
	global $user;
	if (user_access('access all centres'))
		return dh_xfer_all_centres();
	return dh_xfer_own_centres($user->uid);
}

/* Access to the course-list address (get-courses): logins that can Transfer or Add. */
function dh_xfer_may_list_access()
{
	return user_access('transfer course') || user_access('add application');
}

/* May the current login see the course list of $centre: a centre it can Transfer or Add to. */
function dh_xfer_may_list($centre)
{
	if (!is_scalar($centre) || !ctype_digit((string) $centre))
		return FALSE;
	$c = (int) $centre;
	if (user_access('transfer course') && array_key_exists($c, dh_xfer_transfer_centres()))
		return TRUE;
	return user_access('add application') && array_key_exists($c, dh_xfer_add_centres());
}

/* The token the search page gives the popup, and its check on the Transfer save step. */
function dh_xfer_token()
{
	return drupal_get_token('dh-move-to-course');
}
function dh_xfer_token_ok($t)
{
	return is_string($t) && $t !== '' && drupal_valid_token($t, 'dh-move-to-course');
}

/* The centre of a course (0 if there is no such course). */
function dh_xfer_course_centre($course)
{
	return (int) db_query("select c_center from dh_course where c_id = :c", array(':c' => (int) $course))->fetchField();
}

/* TRUE if course $course belongs to centre $centre. */
function dh_xfer_course_in_centre($course, $centre)
{
	$real = dh_xfer_course_centre($course);
	return $real > 0 && $real == (int) $centre;
}

/* Add page app/add/<centre>/<course>: the right address when the course belongs to another centre, else NULL. */
function dh_xfer_add_redirect($centre, $course)
{
	$real = dh_xfer_course_centre($course);
	if ($real > 0 && $real != (int) $centre)
		return 'app/add/' . $real . '/' . (int) $course;
	return NULL;
}

/* A mobile number for comparing: its last 10 digits ('' when it has fewer than 7). */
function dh_xfer_mobile_key($m)
{
	$d = preg_replace('/\D/', '', (string) $m);
	return strlen($d) >= 7 ? substr($d, -10) : '';
}

/* The first word of a first name, lower case. */
function dh_xfer_first_word($n)
{
	$w = preg_split('/\s+/', mb_strtolower(trim((string) $n), 'UTF-8'));
	return (string) $w[0];
}

/* A real date of birth as YYYY-MM-DD, else ''. */
function dh_xfer_dob($dob)
{
	$dob = substr(trim((string) $dob), 0, 10);
	return (preg_match('/^\d{4}-\d{2}-\d{2}$/', $dob) && $dob !== '0000-00-00') ? $dob : '';
}

/**
 * Applications in course $course that look like the same person as application $app_id: same email or same
 * mobile, and same first name (first word) or same date of birth, and not Cancelled, Duplicate, Rejected or
 * Regret. Families often share one email or mobile, so contact alone is not enough. Returns a list of
 * array('id', 'name', 'status') in application order.
 */
function dh_xfer_duplicates($app_id, $course)
{
	$me = db_query("select a_f_name, a_dob, a_email, a_phone_mobile from dh_applicant where a_id = :a", array(':a' => (int) $app_id))->fetchAssoc();
	if (!$me)
		return array();
	$email = mb_strtolower(trim((string) $me['a_email']), 'UTF-8');
	$mobile = dh_xfer_mobile_key($me['a_phone_mobile']);
	if ($email === '' && $mobile === '')
		return array();
	$first = dh_xfer_first_word($me['a_f_name']);
	$dob = dh_xfer_dob($me['a_dob']);
	$out = array();
	$rows = db_query("select a_id, a_f_name, a_m_name, a_l_name, a_dob, a_email, a_phone_mobile, a_status from dh_applicant where a_course = :c order by a_id",
		array(':c' => (int) $course));
	foreach ($rows as $r)
	{
		if (in_array(mb_strtolower(trim((string) $r->a_status), 'UTF-8'), dh_xfer_dead_statuses(), TRUE))
			continue;
		$contact = ($email !== '' && mb_strtolower(trim((string) $r->a_email), 'UTF-8') === $email)
			|| ($mobile !== '' && dh_xfer_mobile_key($r->a_phone_mobile) === $mobile);
		$person = ($first !== '' && dh_xfer_first_word($r->a_f_name) === $first) || ($dob !== '' && dh_xfer_dob($r->a_dob) === $dob);
		if ($contact && $person)
			$out[] = array('id' => (int) $r->a_id, 'name' => trim(preg_replace('/\s+/', ' ', "$r->a_f_name $r->a_m_name $r->a_l_name")), 'status' => (string) $r->a_status);
	}
	return $out;
}

/* The warning on the Add page (HTML, names made safe). */
function dh_xfer_dup_text($matches)
{
	$who = array();
	foreach ($matches as $m)
		$who[] = check_plain($m['name'] . ' (' . $m['status'] . ')');
	return t('Already in this course: !who. Saving this form adds another application for the same person.', array('!who' => implode(', ', $who)));
}

/**
 * Transfer: move application $app_id to course $course (the centre is the course's own centre). $comment goes in
 * the activity; $force = continue even if the person is already in that course. Returns
 * array('status' => 'OK' | 'Failed' | 'Duplicate', 'msg' => text, 'matches' => list for 'Duplicate').
 * The caller checks the Transfer permission (menu) and the page token.
 */
function dh_xfer_move($app_id, $course, $comment, $force)
{
	global $user;
	$fail = function ($msg) { return array('status' => 'Failed', 'msg' => $msg, 'matches' => array()); };
	$app_id = (int) $app_id;
	$new_course = (int) $course;
	$rs = db_query("select a_center, a_course from dh_applicant where a_id = :a", array(':a' => $app_id))->fetchAssoc();
	$new = db_query("select c.c_center, td.td_val3 from dh_course c left join dh_type_detail td on td.td_id = c.c_course_type where c.c_id = :c",
		array(':c' => $new_course))->fetchAssoc();
	if (!$rs || !$new)
		return $fail('Application or course not found');
	$new_centre = (int) $new['c_center'];

	if (!array_key_exists($new_centre, dh_xfer_transfer_centres()))
		return $fail('No access to other centre');
	if ($new['td_val3'] == 'LC')
		return $fail('Can not transfer application to LC');
	if ($new_course == (int) $rs['a_course'])
		return $fail('Source and Destination course cannot be the same!');
	if (!$force)
	{
		$m = dh_xfer_duplicates($app_id, $new_course);
		if ($m)
			return array('status' => 'Duplicate', 'msg' => '', 'matches' => $m);
	}

	$course_name = db_query("select c_name from dh_course where c_id = :c", array(':c' => $rs['a_course']))->fetchField();
	$SYSTEM_RECEIVED = db_query("select td_val1 from dh_type_detail where td_type='COURSE-SYSTEM-STATUS' and td_key='STATUS-RECEIVED'")->fetchField();
	$comment = trim((string) $comment);

	db_insert('dh_log')->fields(array(
		'l_center' => $rs['a_center'], 'l_module' => 'Applicant', 'l_identifier' => $app_id, 'l_event' => 'Status Change',
		'l_msg' => 'Transferred from ' . $course_name . ($comment !== '' ? " ($comment)" : ''), 'l_user' => $user->uid,
	))->execute();

	$fields = array();
	$fields['a_course'] = $new_course;
	$fields['a_center'] = $new_centre;
	$fields['a_transferred_course'] = $rs['a_course'];
	$fields['a_status'] = $SYSTEM_RECEIVED; //STATUS_RECEIVED;
	$fields['a_conf_no'] = '';
	$fields['a_updated'] = date("Y-m-d H:i:s");
	$fields['a_updated_by'] = $user->uid;   // audit trigger (dh_applicant_au) logs l_user = a_updated_by
	db_update('dh_applicant')->fields($fields)->condition('a_id', $app_id)->execute();
	// The new centre may have its own centre referral for this person, and the old
	// centre's may no longer apply: check the referral again (the API transfer does
	// the same through status-trigger.php -> update_status_external).
	set_referral($app_id);
	// Tell the applicant where the application is now (inc/letters.inc).
	dh_send_transfer_email($app_id, $rs['a_course'], $new_course);
	return array('status' => 'OK', 'msg' => '', 'matches' => array());
}
