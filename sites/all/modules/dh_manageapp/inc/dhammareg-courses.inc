<?php
/* DhammaReg course data: the course sheet DhammaReg sent on 19 Dec 2026 (converted to two CSV files: courses, teachers).
   Follow-up to the Thali import (owner OK 20 Dec 2026, "import everything first"):
   - puts each imported course at the centre where it was held (the sheet's CourseSite: Thali 394, Nilaya 395, Aranya 396);
   - a course two centres ran on the same dates (the import made one DIPI course of it) is split when the men were at one
     centre and the women at the other: a new course for one gender, at its centre. Mixed ones wait for DhammaReg's CourseId
     (21 Dec 2026: the revised enrollment file gives each person's CourseId; with it they are split by person);
   - adds each course's teachers (matched to DIPI teachers by name, checked against the code); a teacher whose name matched no
     DIPI teacher is added only after the owner checked who it is (21 Dec 2026: an optional file of DhammaReg teacher => DIPI id).
   NOT included by the module: only deploy/2026-12-dhammareg-courses.php and the tests load it.
   Sends nothing: teacher rows are written directly (the teacher emails go out only from the assign screens), and no
   application status changes.
   Every change is in dh_import_log (source DhammaReg, batch dregc-...) so dh_dregc_undo() can put it back:
     dh_course_centre   row = course,     key "<course>:<from>><to>"
     dh_course_split    row = new course, key "<old course>:<gender moved, or P = by CourseId>:<from>><to>"
     dh_course_teacher  row = ct_id,      key "<course>|<teacher>" */

require_once __DIR__ . '/dhammareg-import.inc';

/* ---------- Reading the two files ---------- */

function dh_dregc_totals()
{
	return array('OM_Sit_Total', 'NM_Sit_Total', 'OF_Sit_Total', 'NF_Sit_Total', 'M_PT_Total', 'F_PT_Total', 'OM_Serve_Total', 'OF_Serve_Total',
		'M_Serve_PT_Total', 'F_Serve_PT_Total');
}

function dh_dregc_course_columns()
{
	return array_merge(array('CourseId', 'LocationId', 'CourseTypeId', 'StartDate', 'EndDate', 'CourseSite', 'NonCenterCourse', 'CancelledFlag'), dh_dregc_totals());
}

function dh_dregc_teacher_columns()
{
	return array('LocationId', 'CourseId', 'RoleType', 'TeacherId', 'FirstName', 'LastName');
}

/* A 'Y-m-d' date as it is, '' when it is anything else. */
function dh_dregc_ymd($v)
{
	$v = trim((string) $v);
	$d = DateTime::createFromFormat('!Y-m-d', $v);
	$e = DateTime::getLastErrors();
	if (!$d || ($e && ($e['warning_count'] || $e['error_count'])) || $d->format('Y-m-d') !== $v)
		return '';
	return $v;
}

/* The courses of the sheet: array('courses' => list, each with its import course key 'key' = location|type|start|end and
   whole-number totals, 'skipped' => rows without a CourseId, location, type or readable dates). */
function dh_dregc_read_courses($path)
{
	list($fh, $head) = dh_dreg_csv_open($path, dh_dregc_course_columns());
	$want = array_intersect_key(array_flip($head), array_flip(dh_dregc_course_columns()));
	$out = array('courses' => array(), 'skipped' => 0);
	while (($r = dh_dreg_csv_next($fh)) !== FALSE)
	{
		$c = dh_dreg_row($r, $want);
		$s = dh_dregc_ymd($c['StartDate']);
		$e = dh_dregc_ymd($c['EndDate']);
		if ($c['CourseId'] === '' || $c['LocationId'] === '' || $c['CourseTypeId'] === '' || $s === '' || $e === '')
		{
			$out['skipped']++;
			continue;
		}
		foreach (dh_dregc_totals() as $t)
			$c[$t] = max(0, (int) $c[$t]);
		$c['key'] = $c['LocationId'] . '|' . $c['CourseTypeId'] . '|' . $s . '|' . $e;
		$out['courses'][] = $c;
	}
	fclose($fh);
	return $out;
}

/* The teacher rows of the sheet: array('rows' => list, 'skipped' => rows without a CourseId). */
function dh_dregc_read_teachers($path)
{
	list($fh, $head) = dh_dreg_csv_open($path, dh_dregc_teacher_columns());
	$want = array_intersect_key(array_flip($head), array_flip(dh_dregc_teacher_columns()));
	$out = array('rows' => array(), 'skipped' => 0);
	while (($r = dh_dreg_csv_next($fh)) !== FALSE)
	{
		$t = dh_dreg_row($r, $want);
		if ($t['CourseId'] === '')
		{
			$out['skipped']++;
			continue;
		}
		$out['rows'][] = $t;
	}
	fclose($fh);
	return $out;
}

/* The teachers the owner checked (21 Dec 2026): DhammaReg teachers whose name matched no DIPI teacher (code only, or not
   found), each with the DIPI teacher they are. */
function dh_dregc_confirmed_columns()
{
	return array('TeacherId', 'FirstName', 'LastName', 'DipiTeacherId');
}

/* One DhammaReg teacher of the sheet: the code as written (case and outer spaces aside) + the name (only letters count). */
function dh_dregc_confirmed_key($tid, $first, $last)
{
	return strtoupper(trim((string) $tid)) . '|' . dh_dregc_norm($first) . '|' . dh_dregc_norm($last);
}

/* The owner's file: key (dh_dregc_confirmed_key) => DIPI teacher id. Refused: an id that is not a number or not a DIPI
   teacher, and one DhammaReg teacher given two ids. Messages name the DhammaReg code and the id only, never a name. */
function dh_dregc_read_confirmed($path)
{
	list($fh, $head) = dh_dreg_csv_open($path, dh_dregc_confirmed_columns());
	$want = array_intersect_key(array_flip($head), array_flip(dh_dregc_confirmed_columns()));
	$out = array();
	try
	{
		while (($r = dh_dreg_csv_next($fh)) !== FALSE)
		{
			$c = dh_dreg_row($r, $want);
			if (!preg_match('/^[1-9][0-9]*$/', $c['DipiTeacherId']))
				throw new Exception("the DIPI teacher id of DhammaReg teacher {$c['TeacherId']} is not a number");
			$t = (int) $c['DipiTeacherId'];
			if (!db_query('select 1 from dh_teacher where t_id = :t', array(':t' => $t))->fetchField())
				throw new Exception("DIPI has no teacher $t (given for DhammaReg teacher {$c['TeacherId']})");
			$k = dh_dregc_confirmed_key($c['TeacherId'], $c['FirstName'], $c['LastName']);
			if (isset($out[$k]) && $out[$k] != $t)
				throw new Exception("DhammaReg teacher {$c['TeacherId']} is given two DIPI teachers ({$out[$k]} and $t)");
			$out[$k] = $t;
		}
	}
	finally
	{
		fclose($fh);
	}
	return $out;
}

/* A CourseId in the form used to compare: trimmed; a number without its leading zeros (the enrollment file has "0001"
   where the course sheet has 1). */
function dh_dregc_cid($v)
{
	$v = trim((string) $v);
	if (ctype_digit($v))
	{
		$v = ltrim($v, '0');
		return $v === '' ? '0' : $v;
	}
	return $v;
}

/* The revised enrollment file DhammaReg sent on 21 Dec 2026: no header row, 26 columns, the old 25 with CourseId as the
   2nd. Only Completed and Left early rows count (the rows the import took); a Completed row wins over a Left one, as in
   dh_dreg_select(). array('ids' => import application key (StudentId|location|type|start|end) => CourseId in compare
   form, or FALSE when the person has two different CourseIds in that course; 'rows' => rows counted, 'ambiguous',
   'no_cid' (rows without a CourseId), 'bad_date'). A file without 26 columns is refused. */
function dh_dregc_read_enrollment_ids($path)
{
	$fh = @fopen($path, 'r');
	if (!$fh)
		throw new Exception('Cannot open the file ' . basename($path));
	if (fread($fh, 3) !== "\xEF\xBB\xBF")
		rewind($fh);
	$out = array('ids' => array(), 'rows' => 0, 'ambiguous' => 0, 'no_cid' => 0, 'bad_date' => 0);
	$found = array();                                             // key => array(status => CourseId => TRUE)
	while (($r = dh_dreg_csv_next($fh)) !== FALSE)
	{
		if (count($r) != 26)
		{
			fclose($fh);
			throw new Exception(basename($path) . ' has ' . count($r) . ' columns in a row; the revised enrollment file has 26, with CourseId as the 2nd');
		}
		$r = array_map('trim', $r);
		$status = $r[8];
		if ($status !== 'Completed' && $status !== 'Left early')
			continue;                                                 // also a header row, if there is one
		$out['rows']++;
		$start = dh_dreg_date($r[3]);
		$end = dh_dreg_date($r[4]);
		if ($start === '' || $end === '')
		{
			$out['bad_date']++;
			continue;
		}
		$cid = dh_dregc_cid($r[1]);
		if ($cid === '' || $cid === 'NULL')
		{
			$out['no_cid']++;
			continue;
		}
		$found[$r[5] . '|' . $r[0] . '|' . $r[2] . '|' . $start . '|' . $end][$status][$cid] = TRUE;
	}
	fclose($fh);
	foreach ($found as $k => $by)
	{
		$ids = array_keys(isset($by['Completed']) ? $by['Completed'] : $by['Left early']);
		$out['ids'][$k] = count($ids) == 1 ? (string) $ids[0] : FALSE;
		if (count($ids) > 1)
			$out['ambiguous']++;
	}
	return $out;
}

/* ---------- Which centre ---------- */

/* The sheet's site names => DIPI centre. A name not listed refuses the whole run (never guessed).
   "Unknown, probably Thali": all 2015-2017, before Nilaya (first course July 2018) and Aranya (November 2019) existed.
   Viratnagar: stays at Thali with a "(Viratnagar)" title (owner 20 Dec 2026). */
function dh_dregc_site_centres()
{
	return array('Dhamma Thali' => 394, 'Unknown, probably Thali' => 394, 'Dhamma Thali Child/Teen Courses' => 394, 'Viratnagar(Bairath)' => 394,
		'Dhamma Nilaya' => 395, 'Dh Nilaya, Jamdoli, Jaipur' => 395, 'Dhamma Aranya' => 396, 'Dhamma Aranya, Chaksu-Jaipur' => 396);
}

/* Men and women of one sheet course: sitting, part-time and serving. */
function dh_dregc_people($c)
{
	return array('M' => $c['OM_Sit_Total'] + $c['NM_Sit_Total'] + $c['M_PT_Total'] + $c['OM_Serve_Total'] + $c['M_Serve_PT_Total'],
		'F' => $c['OF_Sit_Total'] + $c['NF_Sit_Total'] + $c['F_PT_Total'] + $c['OF_Serve_Total'] + $c['F_Serve_PT_Total']);
}

/* What to do with one imported course, from the sheet courses that have its key ($group; their sites are known).
   decided: stay | move | split | wait | no_sheet. to = the centre of the DIPI course. For a split, split_gender's
   applications go to a new course at split_to. targets = sheet CourseId => 'orig' (the DIPI course) or 'new' (the split
   course): where that course's teachers go. A twin with nobody in it gets no target (its course did not run). */
function dh_dregc_decide($group, $sites, $source)
{
	$d = array('decided' => 'no_sheet', 'to' => $source, 'split_gender' => '', 'split_to' => 0, 'targets' => array(), 'sheet_ids' => array(),
		'split_by' => '', 'split_apps' => array(), 'wait_why' => '', 'parts' => array());
	if (!$group)
		return $d;
	$centre = array();
	foreach ($group as $c)
		$centre[$c['CourseId']] = (int) $sites[$c['CourseSite']];
	$d['sheet_ids'] = array_keys($centre);
	$centres = array_values(array_unique($centre));
	if (count($centres) == 1)
	{
		$d['to'] = $centres[0];
		$d['decided'] = $d['to'] == $source ? 'stay' : 'move';
		$d['targets'] = array_fill_keys(array_keys($centre), 'orig');
		return $d;
	}
	$at = array('M' => array(), 'F' => array());                 // gender => centres where the sheet has people of it
	foreach ($group as $c)
		foreach (dh_dregc_people($c) as $g => $n)
			if ($n > 0)
				$at[$g][$centre[$c['CourseId']]] = TRUE;
	$with = array_values(array_unique(array_merge(array_keys($at['M']), array_keys($at['F']))));
	if (count($with) == 1)
	{
		$d['to'] = $with[0];
		$d['decided'] = $d['to'] == $source ? 'stay' : 'move';
		foreach ($centre as $cid => $ce)
			if ($ce == $d['to'])
				$d['targets'][$cid] = 'orig';
		return $d;
	}
	if (count($at['M']) == 1 && count($at['F']) == 1)
	{
		$mc = array_keys($at['M'])[0];
		$fc = array_keys($at['F'])[0];
		$d = array_merge($d, array('decided' => 'split', 'to' => $mc, 'split_gender' => 'F', 'split_to' => $fc, 'split_by' => 'gender'));
		foreach ($centre as $cid => $ce)
			if ($ce == $mc || $ce == $fc)
				$d['targets'][$cid] = $ce == $mc ? 'orig' : 'new';
		return $d;
	}
	$d['decided'] = 'wait';
	return $d;
}

/* For a course the sheet alone cannot place (it waits): each person's CourseId from the revised enrollment file says
   where they sat. $persons = application => CourseId in compare form (FALSE = two CourseIds, NULL = not in the file).
   Everybody at one centre: move or stay. People at two centres: split; the centre with more people keeps the DIPI course
   (a tie: the course's own centre, else the lower centre number), the others (split_apps) go to a new course at theirs.
   Waits (wait_why says why) when any person has no usable CourseId, or people sat at three centres. parts = centre =>
   applications there. */
function dh_dregc_decide_by_person($group, $sites, $source, $persons)
{
	$d = dh_dregc_decide($group, $sites, $source);
	$d = array_merge($d, array('decided' => 'wait', 'to' => $source, 'split_gender' => '', 'split_to' => 0, 'targets' => array(),
		'split_by' => '', 'split_apps' => array(), 'wait_why' => '', 'parts' => array()));
	$centre = array();                                            // CourseId in compare form => centre
	$orig_id = array();                                           // CourseId in compare form => the sheet's own CourseId
	foreach ($group as $c)
	{
		$centre[dh_dregc_cid($c['CourseId'])] = (int) $sites[$c['CourseSite']];
		$orig_id[dh_dregc_cid($c['CourseId'])] = $c['CourseId'];
	}
	if (!$persons)
	{
		$d['wait_why'] = 'nobody in the course';
		return $d;
	}
	$bad = array('no CourseId' => 0, 'two CourseIds' => 0, 'a CourseId of another course' => 0);
	$at = array();                                                // centre => applications
	foreach ($persons as $a => $cid)
	{
		if ($cid === NULL)
			$bad['no CourseId']++;
		elseif ($cid === FALSE)
			$bad['two CourseIds']++;
		elseif (!isset($centre[(string) $cid]))
			$bad['a CourseId of another course']++;
		else
			$at[$centre[(string) $cid]][] = (int) $a;
	}
	$why = array();
	foreach ($bad as $what => $n)
		if ($n)
			$why[] = "$what for $n " . ($n == 1 ? 'person' : 'people');
	if ($why)
	{
		$d['wait_why'] = implode('; ', $why);
		return $d;
	}
	if (count($at) > 2)
	{
		$d['wait_why'] = 'people at ' . count($at) . ' centres';
		return $d;
	}
	ksort($at);
	foreach ($at as $ce => $apps)
	{
		sort($at[$ce]);
		$d['parts'][$ce] = count($apps);
	}
	$order = array_keys($at);
	usort($order, function ($x, $y) use ($at, $source) {
		if (count($at[$x]) != count($at[$y]))
			return count($at[$y]) - count($at[$x]);              // more people first
		if (($x == $source) != ($y == $source))
			return $x == $source ? -1 : 1;                         // then the course's own centre
		return $x - $y;                                          // then the lower centre number
	});
	$d['to'] = $order[0];
	if (count($order) == 1)
		$d['decided'] = $d['to'] == $source ? 'stay' : 'move';
	else
	{
		$d['decided'] = 'split';
		$d['split_by'] = 'courseid';
		$d['split_to'] = $order[1];
		$d['split_apps'] = $at[$order[1]];
	}
	foreach ($centre as $cid => $ce)
		if ($ce == $d['to'] || ($d['split_to'] && $ce == $d['split_to']))
			$d['targets'][$orig_id[$cid]] = $ce == $d['to'] ? 'orig' : 'new';
	return $d;
}

/* The plan for every imported course of the centre (opts: 'centre' = where the import put them, default Thali; 'sites';
   'cids' = dh_dregc_read_enrollment_ids() ids: a course the sheet cannot place is then placed by each person's CourseId).
   array('items' => list of the decision + c_id, key, centre (now), state todo|done, new_course (a split already made),
   'unknown_sites' => site name => sheet courses). A course an earlier run already moved or split is 'done'. */
function dh_dregc_plan($courses, $opts)
{
	$source = isset($opts['centre']) ? (int) $opts['centre'] : DH_DREG_CENTRE;
	$sites = isset($opts['sites']) ? $opts['sites'] : dh_dregc_site_centres();
	$unknown = array();
	$group = array();
	foreach ($courses as $c)
	{
		if (!isset($sites[$c['CourseSite']]))
		{
			$unknown[$c['CourseSite']] = (isset($unknown[$c['CourseSite']]) ? $unknown[$c['CourseSite']] : 0) + 1;
			continue;
		}
		$group[$c['key']][] = $c;
	}
	$done = array();                                              // course => array('move' => TRUE, 'split' => new course)
	foreach (db_query("select il_table, il_row, il_key from dh_import_log where il_source = :s and il_table in ('dh_course_centre', 'dh_course_split')",
		array(':s' => DH_DREG_SOURCE)) as $l)
	{
		if ($l->il_table === 'dh_course_centre' && preg_match('/^(\d+):(\d+)>(\d+)$/', $l->il_key, $m) && (int) $m[2] == $source)
			$done[(int) $m[1]]['move'] = TRUE;
		elseif ($l->il_table === 'dh_course_split' && preg_match('/^(\d+):([MFP]):(\d+)>(\d+)$/', $l->il_key, $m) && (int) $m[3] == $source)
			$done[(int) $m[1]]['split'] = (int) $l->il_row;
	}
	$items = array();
	foreach (db_query("select il.il_row, il.il_key, c.c_center from dh_import_log il join dh_course c on c.c_id = il.il_row
		where il.il_source = :s and il.il_table = 'dh_course' and c.from_migration = :s2 and ifnull(c.c_deleted, 0) = 0 order by il.il_row",
		array(':s' => DH_DREG_SOURCE, ':s2' => DH_DREG_SOURCE)) as $r)
	{
		$cid = (int) $r->il_row;
		if ((int) $r->c_center != $source && !isset($done[$cid]))
			continue;                                               // not this centre's (or staff moved it): never touched
		$g = isset($group[$r->il_key]) ? $group[$r->il_key] : array();
		$new = isset($done[$cid]['split']) ? $done[$cid]['split'] : 0;
		$d = dh_dregc_decide($g, $sites, $source);
		if ($d['decided'] === 'wait' && isset($opts['cids']))
			$d = dh_dregc_decide_by_person($g, $sites, $source, dh_dregc_persons($new ? array($cid, $new) : array($cid), $opts['cids']));
		$items[] = $d + array('c_id' => $cid, 'key' => $r->il_key, 'centre' => (int) $r->c_center, 'state' => isset($done[$cid]) ? 'done' : 'todo',
			'new_course' => $new);
	}
	return array('items' => $items, 'unknown_sites' => $unknown);
}

/* The applications of the courses (the DIPI course and, once split, its new course) => their CourseId from $cids
   (NULL: not imported, or not in the enrollment file; FALSE: two CourseIds). */
function dh_dregc_persons($courses, $cids)
{
	$out = array();
	foreach (db_query("select a.a_id, il.il_key from dh_applicant a left join dh_import_log il on il.il_table = 'dh_applicant' and il.il_row = a.a_id
		and il.il_source = :s where a.a_course in (:c) order by a.a_id", array(':s' => DH_DREG_SOURCE, ':c' => $courses)) as $r)
		$out[(int) $r->a_id] = ($r->il_key !== NULL && array_key_exists($r->il_key, $cids)) ? $cids[$r->il_key] : NULL;
	return $out;
}

/* ---------- Moving and splitting ---------- */

/* Course statistics of one course, counted again (as the finalize does). */
function dh_dregc_stat($cid)
{
	db_delete('dh_course_stat')->condition('cs_course', $cid)->execute();
	foreach (db_query("select ifnull(a_gender, '') g, ifnull(a_status, '') st, a_old, count(a_id) tot from dh_applicant where a_course = :c
		group by ifnull(a_gender, ''), ifnull(a_status, ''), a_old", array(':c' => $cid)) as $s)
		db_insert('dh_course_stat')->fields(array('cs_course' => $cid, 'cs_old' => $s->a_old, 'cs_gender' => $s->g, 'cs_status' => $s->st, 'cs_count' => $s->tot))->execute();
}

function dh_dregc_centre_name($centre)
{
	return (string) db_query('select c_name from dh_center where c_id = :c', array(':c' => $centre))->fetchField();
}

/* One course and everything of it that carries a centre: its applications, their reviews and student course rows.
   The course's own Change Log gets the centre change (trigger), by $uid. Returns the number of applications. */
function dh_dregc_move($cid, $from, $to, $uid)
{
	if (!db_update('dh_course')->fields(array('c_center' => $to, 'c_updated_by' => $uid))->condition('c_id', $cid)->condition('c_center', $from)->execute())
		throw new Exception("Course $cid is no longer at centre $from");
	$apps = db_query('select a_id from dh_applicant where a_course = :c', array(':c' => $cid))->fetchCol();
	db_update('dh_applicant')->fields(array('a_center' => $to))->condition('a_course', $cid)->execute();
	db_update('dh_student_course')->fields(array('sc_center' => $to))->condition('sc_course', $cid)->execute();
	if ($apps)
		db_update('dh_applicant_reviews')->fields(array('ar_center' => $to))->condition('ar_applicant', $apps, 'IN')->execute();
	return count($apps);
}

/* A new course like $cid (type, dates, title, finalized, kept away from the dhamma.org push) at $centre. */
function dh_dregc_copy_course($cid, $centre, $batch, $uid)
{
	$o = db_query('select * from dh_course where c_id = :c', array(':c' => $cid))->fetchAssoc();
	$f = array('c_center' => (int) $centre, 'c_comments' => "DhammaReg course data $batch: made from course $cid",
		'c_finalize_requested' => 0, 'c_finalize_mail' => 0, 'c_deleted' => 0, 'c_cancelled' => 0, 'c_list_only' => 0,
		'c_created_by' => (int) $uid, 'from_migration' => DH_DREG_SOURCE);
	foreach (array('c_course_type', 'c_start', 'c_end', 'c_description', 'c_status_om', 'c_status_of', 'c_status_nm', 'c_status_nf',
		'c_status_svr_m', 'c_status_svr_f', 'c_status', 'c_finalized', 'c_finalized_tstamp', 'c_processed') as $k)
		$f[$k] = $o[$k];
	return (int) db_insert('dh_course')->fields($f)->execute();
}

/* Applications of a dry run: array('moved', 'split', 'new_course' => 0). */
function dh_dregc_count_item($it)
{
	$n = function ($sql, $a) { return (int) db_query($sql, $a)->fetchField(); };
	$r = array('moved' => 0, 'split' => 0, 'new_course' => 0);
	$all = $n('select count(*) from dh_applicant where a_course = :c', array(':c' => $it['c_id']));
	if ($it['decided'] === 'split')
		$r['split'] = $it['split_by'] === 'courseid' ? count($it['split_apps'])
			: $n('select count(*) from dh_applicant where a_course = :c and a_gender = :g', array(':c' => $it['c_id'], ':g' => $it['split_gender']));
	if ($it['to'] != $it['centre'])
		$r['moved'] = $all - $r['split'];
	return $r;
}

/* Moves (and splits) one course, all in one transaction, everything logged for the undo. */
function dh_dregc_apply_item($it, $batch, $uid)
{
	$cid = (int) $it['c_id'];
	$from = (int) $it['centre'];
	$r = array('moved' => 0, 'split' => 0, 'new_course' => 0);
	$txn = db_transaction();
	try
	{
		if ($it['decided'] === 'split')
		{
			$g = $it['split_gender'];
			$to2 = (int) $it['split_to'];
			$who = $g === 'F' ? 'women' : 'men';
			$byid = $it['split_by'] === 'courseid';
			if ($byid)
			{
				$apps = array_map('intval', $it['split_apps']);
				if (!$apps || (int) db_query('select count(*) from dh_applicant where a_course = :c and a_id in (:a)', array(':c' => $cid, ':a' => $apps))->fetchField() != count($apps))
					throw new Exception("Course $cid: its applications changed since the plan was made");
			}
			else
				$apps = db_query('select a_id from dh_applicant where a_course = :c and a_gender = :g', array(':c' => $cid, ':g' => $g))->fetchCol();
			$new = dh_dregc_copy_course($cid, $to2, $batch, $uid);
			if ($apps)
			{
				db_update('dh_applicant')->fields(array('a_course' => $new, 'a_center' => $to2))->condition('a_id', $apps, 'IN')->condition('a_course', $cid)->execute();
				db_update('dh_student_course')->fields(array('sc_course' => $new, 'sc_center' => $to2))->condition('sc_course', $cid)->condition('sc_applicant', $apps, 'IN')->execute();
				db_update('dh_applicant_reviews')->fields(array('ar_center' => $to2))->condition('ar_applicant', $apps, 'IN')->execute();
			}
			dh_dreg_log($batch, 'dh_course_split', $new, $cid . ':' . ($byid ? 'P' : $g) . ":$from>$to2");
			dh_dregc_stat($cid);
			dh_dregc_stat($new);
			if ($byid)
			{
				dh_course_log_note($cid, 'dhammareg', 'Split by CourseId: ' . count($apps) . " applications moved to course $new at "
					. dh_dregc_centre_name($to2) . ", where each person's DhammaReg CourseId says they sat. Batch $batch.", $uid);
				dh_course_log_note($new, 'dhammareg', "Made from course $cid: " . count($apps) . " applications whose DhammaReg CourseId says "
					. "they sat at this centre. Batch $batch.", $uid);
			}
			else
			{
				dh_course_log_note($cid, 'dhammareg', "Split by gender: the $who (" . count($apps) . " applications) moved to course $new at "
					. dh_dregc_centre_name($to2) . ", where the DhammaReg course data says they sat. Batch $batch.", $uid);
				dh_course_log_note($new, 'dhammareg', "Made from course $cid: its $who (" . count($apps) . " applications), who sat at this centre "
					. "as the DhammaReg course data says. Batch $batch.", $uid);
			}
			$r['split'] = count($apps);
			$r['new_course'] = $new;
		}
		$to = (int) $it['to'];
		if ($to != $from)
		{
			$r['moved'] = dh_dregc_move($cid, $from, $to, $uid);
			dh_dreg_log($batch, 'dh_course_centre', $cid, "$cid:$from>$to");
		}
	}
	catch (Throwable $t)
	{
		$txn->rollback();
		throw $t;
	}
	unset($txn);
	return $r;
}

/* ---------- Teachers ---------- */

/* A name for matching: letters only, lower case. */
function dh_dregc_norm($s)
{
	return preg_replace('/[^a-z]/', '', strtolower((string) $s));
}

/* Every DIPI teacher by full name (first + middle + last), by first|last, and by code (t_code, t_unique_code). */
function dh_dregc_teacher_index()
{
	$idx = array('name' => array(), 'fl' => array(), 'code' => array());
	foreach (db_query('select t_id, t_code, t_unique_code, t_f_name, t_m_name, t_l_name from dh_teacher') as $t)
	{
		$id = (int) $t->t_id;
		foreach (array($t->t_code, $t->t_unique_code) as $c)
		{
			$c = strtoupper(trim((string) $c));
			if ($c !== '')
				$idx['code'][$c][$id] = $id;
		}
		$full = dh_dregc_norm($t->t_f_name . $t->t_m_name . $t->t_l_name);
		if ($full !== '')
			$idx['name'][$full][$id] = $id;
		$fl = dh_dregc_norm($t->t_f_name) . '|' . dh_dregc_norm($t->t_l_name);
		if ($fl !== '|')
			$idx['fl'][$fl][$id] = $id;
	}
	return $idx;
}

/* One sheet teacher => array('how', 't_id'). Added only when the name points to exactly one DIPI teacher and the code does
   not point to someone else ('name', 'name+code'), or when the owner's file ($confirmed, dh_dregc_read_confirmed) says
   who it is ('confirmed'; it only fills gaps: a name match stays). Not added: 'code_only' (the owner checks the names
   first), 'conflict', 'several', 'not_found', 'unknown' (** = DhammaReg does not know the teacher). */
function dh_dregc_match($row, $idx, $confirmed = array())
{
	$m = dh_dregc_match_auto($row, $idx);
	if ($confirmed && $m['how'] !== 'name' && $m['how'] !== 'name+code')
	{
		$k = dh_dregc_confirmed_key($row['TeacherId'], $row['FirstName'], $row['LastName']);
		if (isset($confirmed[$k]))
			return array('how' => 'confirmed', 't_id' => (int) $confirmed[$k]);
	}
	return $m;
}

/* The match by name and code alone. */
function dh_dregc_match_auto($row, $idx)
{
	$tid = strtoupper(trim((string) $row['TeacherId']));
	if ($tid === '' || $tid === '**')
		return array('how' => 'unknown', 't_id' => 0);
	$full = dh_dregc_norm($row['FirstName'] . $row['LastName']);
	$fl = dh_dregc_norm($row['FirstName']) . '|' . dh_dregc_norm($row['LastName']);
	$byname = ($full !== '' && isset($idx['name'][$full])) ? $idx['name'][$full] : (($fl !== '|' && isset($idx['fl'][$fl])) ? $idx['fl'][$fl] : array());
	$bycode = isset($idx['code'][$tid]) ? $idx['code'][$tid] : array();
	if (count($byname) == 1)
	{
		$one = reset($byname);
		if ($bycode && !isset($bycode[$one]))
			return array('how' => 'conflict', 't_id' => 0);
		return array('how' => isset($bycode[$one]) ? 'name+code' : 'name', 't_id' => $one);
	}
	if (count($byname) > 1)
	{
		$both = array_intersect_key($byname, $bycode);
		return count($both) == 1 ? array('how' => 'name+code', 't_id' => reset($both)) : array('how' => 'several', 't_id' => 0);
	}
	if (count($bycode) == 1)
		return array('how' => 'code_only', 't_id' => reset($bycode));
	return array('how' => 'not_found', 't_id' => 0);
}

/* The teacher rows to add: array('add' => list(item, part, t_id, type, CourseId, TeacherId, how), 'skipped' => reason => rows,
   'lists' => reason => "CourseId TeacherId" (no names), 'how' => match kind => added rows, 'confirmed_used' => key => TRUE
   for each line of the owner's file that matched a sheet teacher). One row per teacher per course. */
function dh_dregc_teacher_plan($rows, $items, $idx, $confirmed = array())
{
	$where = array();                                             // sheet CourseId => array(item, part or '' = course not placed)
	foreach ($items as $i => $it)
		foreach ($it['sheet_ids'] as $cid)
			$where[$cid] = array($i, isset($it['targets'][$cid]) ? $it['targets'][$cid] : '');
	$out = array('add' => array(), 'skipped' => array(), 'lists' => array(), 'how' => array(), 'confirmed_used' => array());
	$seen = array();
	foreach ($rows as $r)
	{
		$why = '';
		if (!in_array($r['RoleType'], array('Conducting', 'Training'), TRUE))
			$why = 'role';
		elseif (!isset($where[$r['CourseId']]))
			$why = 'not_imported';
		elseif ($where[$r['CourseId']][1] === '')
			$why = $items[$where[$r['CourseId']][0]]['decided'] === 'wait' ? 'course_waits' : 'twin_empty';
		else
		{
			$m = dh_dregc_match($r, $idx, $confirmed);
			if ($m['how'] === 'confirmed')
				$out['confirmed_used'][dh_dregc_confirmed_key($r['TeacherId'], $r['FirstName'], $r['LastName'])] = TRUE;
			list($i, $part) = $where[$r['CourseId']];
			if (!$m['t_id'] || $m['how'] === 'code_only')
				$why = $m['how'];
			elseif (isset($seen["$i|$part|{$m['t_id']}"]))
				$why = 'duplicate';
		}
		if ($why !== '')
		{
			$out['skipped'][$why] = (isset($out['skipped'][$why]) ? $out['skipped'][$why] : 0) + 1;
			$out['lists'][$why][] = $r['CourseId'] . ' ' . $r['TeacherId'];
			continue;
		}
		$seen["$i|$part|{$m['t_id']}"] = TRUE;
		$out['how'][$m['how']] = (isset($out['how'][$m['how']]) ? $out['how'][$m['how']] : 0) + 1;
		$out['add'][] = array('item' => $i, 'part' => $part, 't_id' => $m['t_id'], 'type' => $r['RoleType'], 'CourseId' => $r['CourseId'],
			'TeacherId' => $r['TeacherId'], 'how' => $m['how']);
	}
	return $out;
}

/* One teacher row: Confirmed, group 1, Sees left empty (= the teacher's own side), with its Course-Teacher log line. */
function dh_dregc_add_teacher($course, $a, $batch, $uid)
{
	$now = date('Y-m-d H:i:s');
	$txn = db_transaction();
	try
	{
		$ct = (int) db_insert('dh_course_teacher')->fields(array('ct_course' => (int) $course, 'ct_teacher' => (int) $a['t_id'], 'ct_type' => $a['type'],
			'ct_status' => 'Confirmed', 'ct_group' => 1, 'ct_sees' => NULL, 'ct_created' => $now, 'ct_created_by' => (int) $uid,
			'ct_updated' => $now, 'ct_updated_by' => (int) $uid))->execute();
		$centre = (int) db_query('select c_center from dh_course where c_id = :c', array(':c' => $course))->fetchField();
		db_insert('dh_log')->fields(array('l_center' => $centre, 'l_module' => 'Course-Teacher', 'l_identifier' => $ct, 'l_event' => 'Change',
			'l_msg' => "Added from DhammaReg course data ({$a['type']}" . ((isset($a['how']) && $a['how'] === 'confirmed') ? ', checked by the owner' : '') . "). Batch $batch.", 'l_tstamp' => $now, 'l_user' => (int) $uid))->execute();
		dh_dreg_log($batch, 'dh_course_teacher', $ct, "$course|{$a['t_id']}");
	}
	catch (Throwable $t)
	{
		$txn->rollback();
		throw $t;
	}
	unset($txn);
	return $ct;
}

/* ---------- The run ---------- */

/* Dry run (apply FALSE: writes nothing) or apply. opts: apply, batch, uid, centre, sites, cids (dh_dregc_read_enrollment_ids),
   confirmed (dh_dregc_read_confirmed). Returns the summary; 'refused' is set (and nothing is written) when the sheet has a
   site name not in the list. */
function dh_dregc_run($courses, $teachers, $opts)
{
	$apply = !empty($opts['apply']);
	$batch = $opts['batch'];
	$uid = (int) $opts['uid'];
	$sum = array('courses' => array_fill_keys(array('move', 'split', 'stay', 'wait', 'no_sheet', 'done'), 0), 'apps_moved' => 0, 'apps_split' => 0,
		'to_centre' => array(), 'teachers_added' => 0, 'teachers_existing' => 0, 'teacher_how' => array(), 'teacher_skipped' => array(),
		'teacher_lists' => array(), 'wait_list' => array(), 'no_sheet_list' => array(), 'refused' => '', 'split_by_courseid' => 0, 'courseid_list' => array(),
		'confirmed_unused' => array());
	$plan = dh_dregc_plan($courses, $opts);
	if ($plan['unknown_sites'])
	{
		$sum['refused'] = 'site names not in the list: ' . json_encode($plan['unknown_sites']);
		return $sum;
	}
	foreach ($plan['items'] as $i => $it)
	{
		$sum['courses'][$it['state'] === 'done' ? 'done' : $it['decided']]++;
		if ($it['state'] === 'done')
			continue;
		if ($it['decided'] === 'wait')
			$sum['wait_list'][] = $it['c_id'] . ' ' . $it['key'] . ($it['wait_why'] !== '' ? " ({$it['wait_why']})" : '');
		if ($it['parts'])
		{
			$sum['courseid_list'][] = $it['c_id'] . ' ' . $it['key'] . ' ' . $it['decided'] . ': people per centre ' . json_encode($it['parts'])
				. ', course at ' . $it['to'] . ($it['split_to'] ? ', new course at ' . $it['split_to'] : '');
			if ($it['decided'] === 'split')
				$sum['split_by_courseid']++;
		}
		if ($it['decided'] === 'no_sheet')
			$sum['no_sheet_list'][] = $it['c_id'] . ' ' . $it['key'];
		if ($it['decided'] !== 'move' && $it['decided'] !== 'split')
			continue;
		$r = $apply ? dh_dregc_apply_item($it, $batch, $uid) : dh_dregc_count_item($it);
		$sum['apps_moved'] += $r['moved'];
		$sum['apps_split'] += $r['split'];
		if ($r['moved'])
			$sum['to_centre'][$it['to']] = (isset($sum['to_centre'][$it['to']]) ? $sum['to_centre'][$it['to']] : 0) + 1;
		if ($r['new_course'])
			$plan['items'][$i]['new_course'] = $r['new_course'];
	}
	$confirmed = isset($opts['confirmed']) ? $opts['confirmed'] : array();
	$tp = dh_dregc_teacher_plan($teachers, $plan['items'], dh_dregc_teacher_index(), $confirmed);
	foreach (array_diff_key($confirmed, $tp['confirmed_used']) as $k => $t)
		$sum['confirmed_unused'][] = strstr($k, '|', TRUE);               // the DhammaReg code only, never the name
	$sum['teacher_skipped'] = $tp['skipped'];
	$sum['teacher_lists'] = $tp['lists'];
	$sum['teacher_how'] = $tp['how'];
	foreach ($tp['add'] as $a)
	{
		$it = $plan['items'][$a['item']];
		$course = $a['part'] === 'new' ? (int) $it['new_course'] : (int) $it['c_id'];
		if ($course && db_query('select 1 from dh_course_teacher where ct_course = :c and ct_teacher = :t limit 1', array(':c' => $course, ':t' => $a['t_id']))->fetchField())
		{
			$sum['teachers_existing']++;
			continue;
		}
		if ($apply)
		{
			if (!$course)
				throw new Exception("No split course for course {$it['c_id']}");
			dh_dregc_add_teacher($course, $a, $batch, $uid);
		}
		$sum['teachers_added']++;
	}
	return $sum;
}

/* ---------- Undo ---------- */

/* Puts a batch back: teacher rows deleted (a row staff changed since is kept), splits joined again, courses moved back
   (a course staff moved again is kept where it is). The dry run only counts the log rows. */
function dh_dregc_undo($batch, $apply, $uid)
{
	$r = array('log_rows' => db_query('select il_table, count(*) from dh_import_log where il_source = :s and il_batch = :b group by il_table',
		array(':s' => DH_DREG_SOURCE, ':b' => $batch))->fetchAllKeyed());
	if (!$apply)
		return $r;
	$r += array('teachers_deleted' => 0, 'teachers_kept' => 0, 'splits_undone' => 0, 'moves_undone' => 0, 'kept' => 0);
	$logs = function ($table) use ($batch) {
		return db_query('select il_id, il_row, il_key from dh_import_log where il_source = :s and il_batch = :b and il_table = :t order by il_id desc',
			array(':s' => DH_DREG_SOURCE, ':b' => $batch, ':t' => $table))->fetchAll();
	};
	foreach ($logs('dh_course_teacher') as $l)
	{
		$ct = db_query('select ct_status, ct_updated_by from dh_course_teacher where ct_id = :i', array(':i' => $l->il_row))->fetchAssoc();
		if ($ct && ((int) $ct['ct_updated_by'] != $uid || $ct['ct_status'] !== 'Confirmed'))
		{
			$r['teachers_kept']++;
			continue;
		}
		$txn = db_transaction();
		try
		{
			db_delete('dh_course_teacher')->condition('ct_id', $l->il_row)->execute();
			db_delete('dh_log')->condition('l_module', 'Course-Teacher')->condition('l_identifier', $l->il_row)->condition('l_user', (int) $uid)->execute();
			db_delete('dh_import_log')->condition('il_id', $l->il_id)->execute();
		}
		catch (Throwable $t)
		{
			$txn->rollback();
			throw $t;
		}
		unset($txn);
		$r['teachers_deleted']++;
	}
	foreach ($logs('dh_course_split') as $l)
	{
		$new = (int) $l->il_row;
		$orig = (int) $l->il_key;                                   // the key starts with the old course id
		$oc = (int) db_query('select c_center from dh_course where c_id = :c', array(':c' => $orig))->fetchField();
		if (!$oc || db_query('select 1 from dh_course_teacher where ct_course = :c limit 1', array(':c' => $new))->fetchField())
		{
			$r['kept']++;                                             // the old course is gone, or staff gave the new one a teacher
			continue;
		}
		$txn = db_transaction();
		try
		{
			$apps = db_query('select a_id from dh_applicant where a_course = :c', array(':c' => $new))->fetchCol();
			if ($apps)
			{
				db_update('dh_applicant')->fields(array('a_course' => $orig, 'a_center' => $oc))->condition('a_id', $apps, 'IN')->execute();
				db_update('dh_applicant_reviews')->fields(array('ar_center' => $oc))->condition('ar_applicant', $apps, 'IN')->execute();
			}
			db_update('dh_student_course')->fields(array('sc_course' => $orig, 'sc_center' => $oc))->condition('sc_course', $new)->execute();
			db_delete('dh_course_stat')->condition('cs_course', $new)->execute();
			db_delete('dh_course_log')->condition('crl_course', $new)->execute();
			db_delete('dh_course')->condition('c_id', $new)->execute();
			dh_dregc_stat($orig);
			dh_course_log_note($orig, 'dhammareg', 'Split undone: the ' . count($apps) . " applications of course $new are back in this course. Batch $batch (undo).", $uid);
			db_delete('dh_import_log')->condition('il_id', $l->il_id)->execute();
		}
		catch (Throwable $t)
		{
			$txn->rollback();
			throw $t;
		}
		unset($txn);
		$r['splits_undone']++;
	}
	foreach ($logs('dh_course_centre') as $l)
	{
		if (!preg_match('/^(\d+):(\d+)>(\d+)$/', $l->il_key, $m))
			continue;
		list(, $cid, $from, $to) = array_map('intval', $m);
		if ((int) db_query('select c_center from dh_course where c_id = :c', array(':c' => $cid))->fetchField() != $to)
		{
			$r['kept']++;                                             // staff moved it again: left where it is
			continue;
		}
		$txn = db_transaction();
		try
		{
			dh_dregc_move($cid, $to, $from, $uid);
			db_delete('dh_import_log')->condition('il_id', $l->il_id)->execute();
		}
		catch (Throwable $t)
		{
			$txn->rollback();
			throw $t;
		}
		unset($txn);
		$r['moves_undone']++;
	}
	return $r;
}
