<?php
/* Passing an LC review to another teacher (29 Nov 2026): one place for the AT Portal and the email review link, so both
   always do the same. The new teacher is saved (the review-row trigger dh_lc_bu then clears the old teacher's link code,
   so their link stops working), the Activity Log says who passed it to whom, the new teacher is sent the review request
   (with a new link code) and the student is told ("Recommending AT Changed" / "Area AT Changed", inc/letter-protect.inc).
   The status does not change. Who may act, and whether the step is open, is checked by the caller: the AT Portal by its
   own rules (dh_atportal_review_form / _submit), the email link by dh_lc_transfer_cli(). */

/* Two teacher names are the same when they differ only in capitals or spaces. */
function dh_lc_same_name($a, $b)
{
	$norm = function ($v) { return strtolower(preg_replace('/\s+/', ' ', trim((string) $v))); };
	return $norm($a) !== '' && $norm($a) === $norm($b);
}

/* The teachers a review step can be passed to (name => name and area), as on the AT Portal:
     'reco'  Active teachers with an email in DIPI (the review request goes by email);
     'area'  Active CAT / Full-T / LC Area teachers; for a 60-day course CAT only.
   Never the present teacher of that step. */
function dh_lc_transfer_options($app_id, $kind)
{
	$r = db_query("select al.al_recommending, al.al_area_at, td.td_key from dh_applicant a join dh_applicant_lc al on al.al_applicant = a.a_id
		left join dh_course c on c.c_id = a.a_course left join dh_type_detail td on td.td_id = c.c_course_type where a.a_id = :a", array(':a' => (int) $app_id))->fetchAssoc();
	if (!$r || !in_array($kind, array('reco', 'area'), TRUE))
		return array();
	if ($kind == 'reco')
		$where = "t_status = 'Active' and ifnull(t_email, '') <> ''";
	elseif ($r['td_key'] == '60-DayOSC')
		$where = "t_status = 'Active' and t_cat = 1";
	else
		$where = "t_status = 'Active' and (t_cat = 1 or t_full_t = 1 or t_lc_area = 1)";
	$opts = db_query("select CONCAT(t_f_name, ' ', t_l_name) as name, CONCAT(t_f_name, ' ', t_l_name, '  ', IF(t_area != '', CONCAT('(', t_area, ')'), '')) as label
		from dh_teacher where $where order by t_f_name, t_l_name")->fetchAllKeyed();
	$present = $kind == 'reco' ? $r['al_recommending'] : $r['al_area_at'];
	foreach (array_keys($opts) as $n)
		if (dh_lc_same_name($n, $present))
			unset($opts[$n]);
	return $opts;
}

/* Pass the Recommending AT ('reco') or Area AT ('area') step of an LC application to $to, saved as $uid.
   $via 'email' marks the log line "(by email link)". Returns array('ok' => TRUE|FALSE, 'msg' => what to tell the teacher). */
function dh_lc_transfer_teacher($app_id, $kind, $to, $comment, $uid, $via = '')
{
	$app_id = (int) $app_id;
	$to = trim((string) $to);
	$comment = trim((string) $comment);
	$cur = db_query("select a.a_center, al.al_recommending, al.al_area_at from dh_applicant a join dh_applicant_lc al on al.al_applicant = a.a_id where a.a_id = :a",
		array(':a' => $app_id))->fetchAssoc();
	if (!$cur || !in_array($kind, array('reco', 'area'), TRUE))
		return array('ok' => FALSE, 'msg' => 'This application was not found.');
	$present = $kind == 'reco' ? (string) $cur['al_recommending'] : (string) $cur['al_area_at'];
	$role = $kind == 'reco' ? 'Recommending AT' : 'Area AT';
	if (dh_lc_same_name($to, $present))
		return array('ok' => FALSE, 'msg' => "$present is already the $role. Please choose another teacher.");
	if ($to === '' || !array_key_exists($to, dh_lc_transfer_options($app_id, $kind)))
		return array('ok' => FALSE, 'msg' => 'Please choose a teacher from the list.');

	// a_updated_by first: the review-row trigger writes "RecoAT/AreaT Assigned to ..." under it.
	db_update('dh_applicant')->fields(array('a_updated_by' => (int) $uid))->condition('a_id', $app_id)->execute();
	db_update('dh_applicant_lc')->fields(array($kind == 'reco' ? 'al_recommending' : 'al_area_at' => $to))->condition('al_applicant', $app_id)->execute();
	logit($cur['a_center'], 'LC Workflow', $app_id, ($kind == 'reco' ? 'RecoAT' : 'AreaT') . " Transfer from $present to $to" .
		($comment !== '' ? " (Comment: $comment)" : '') . ($via == 'email' ? ' (by email link)' : ''), (int) $uid);
	if ($kind == 'reco')
	{
		dh_send_letter('r-teacher', $app_id, 'R-ATReview');
		// The student is told who reviews it now - not when the review mail could not go (teacher without an email:
		// dh_send_letter moved it back to the centre, R-ATTransfer, and sent the "Recommending AT Returned" letter).
		if (db_query("select a_status from dh_applicant where a_id = :a", array(':a' => $app_id))->fetchField() == 'R-ATReview')
			dh_lc_teacher_letter($app_id, 'reco', $present);
	}
	else
	{
		dh_send_letter('a-teacher', $app_id, 'A-ATReview');
		dh_lc_teacher_letter($app_id, 'area', $present);
	}
	return array('ok' => TRUE, 'msg' => "Sent to $to for the $role review.");
}

/* The email review link (applicant site review-lc.php) runs, from the DIPI root:
     php lc-transfer-trigger.php <application-id> reco|area <new teacher, base64> [comment, base64]
   (base64 so a name or comment in any language reaches DIPI unchanged: PHP's shell quoting can drop letters that are
   not plain English when the server's locale is not UTF-8.)
   Like the other email-link actions it may act only on its own open step (the Recommending AT link while that teacher
   has not decided; the Area AT link after the Recommending AT approved and while the Area AT has not decided), until the
   day after the course start, saved as the "Reco-AT" / "Area-T" system user.
   Returns array('code' => exit code 0 done / 1 nothing changed, 'out' => one JSON line {"ok":...,"msg":"..."}). */
function dh_lc_transfer_cli($args)
{
	$res = function ($ok, $msg) { return array('code' => $ok ? 0 : 1, 'out' => json_encode(array('ok' => (bool) $ok, 'msg' => $msg))); };
	$args = array_values((array) $args);
	if (count($args) < 4)
		return $res(FALSE, 'Usage: lc-transfer-trigger.php <application-id> reco|area <new teacher, base64> [comment, base64]');
	if (!ctype_digit((string) $args[1]))
		return $res(FALSE, 'The application id must be a number.');
	$kind = (string) $args[2];
	if (!in_array($kind, array('reco', 'area'), TRUE))
		return $res(FALSE, 'The step must be reco or area.');
	$to = base64_decode((string) $args[3], TRUE);
	if ($to === FALSE)
		return $res(FALSE, 'The teacher name could not be read.');
	$comment = isset($args[4]) ? base64_decode((string) $args[4], TRUE) : '';
	if ($comment === FALSE)
		return $res(FALSE, 'The comment could not be read.');
	$id = (int) $args[1];
	$r = db_query("select a.a_status, c.c_start, al.al_recommending_approved r, al.al_area_at_approved ar from dh_applicant a
		join dh_applicant_lc al on al.al_applicant = a.a_id left join dh_course c on c.c_id = a.a_course where a.a_id = :a", array(':a' => $id))->fetchAssoc();
	if (!$r)
		return $res(FALSE, 'This application was not found.');
	if (time() > strtotime('+1 day', strtotime((string) $r['c_start'])))
		return $res(FALSE, 'The course has already started, so nothing was changed.');
	$st = strtolower((string) $r['a_status']);
	$reco_open = ($st == 'r-atreview') || ($st == 'errors' && !in_array($r['r'], array('Approved', 'Rejected', 'Transfer to Registrar')));
	$area_open = ($st == 'a-atreview') || ($st == 'errors' && $r['r'] == 'Approved' && !in_array($r['ar'], array('Approved', 'Rejected')));
	if ($kind == 'reco' && !$reco_open)
		return $res(FALSE, 'This review step is already decided, so nothing was changed.');
	if ($kind == 'area' && !$area_open)
		return $res(FALSE, $reco_open ? 'This review step is not open yet, so nothing was changed.' : 'This review step is already decided, so nothing was changed.');
	$uid = (int) db_query("select td_val1 from dh_type_detail where td_type = 'COURSE-APPLICANT' and td_key = :k",
		array(':k' => $kind == 'reco' ? 'COURSE-R-AT-UID' : 'COURSE-A-AT-UID'))->fetchField();
	$out = dh_lc_transfer_teacher($id, $kind, $to, $comment, $uid, 'email');
	return $res($out['ok'], $out['msg']);
}
