<?php

require_once 'vendor/autoload.php';
use Mailgun\Mailgun;

define('DELIVERY_TYPE_EMAIL', 1);
define('DELIVERY_TYPE_SMS', 2);
define('DELIVERY_TYPE_BOTH', 3);



function dh_manage_letters()
{
	global $user;
	$centre_id = arg(1);
	$letter_id = arg(3);
	// letter_id_load only checks that the letter exists: a letter in the URL must also be this centre's.
	if (in_array(arg(2), array('view', 'preview', 'edit', 'copy', 'delete', 'restore', 'delattach')) && !dh_letter_in_centre($letter_id, $centre_id))
		return MENU_NOT_FOUND;
	switch( arg(2) )
	{
		case 'add':
			if ( ! dh_letters_access('manage') ) { drupal_access_denied(); return; }
			return drupal_get_form('dh_letters_form');
			break;
		case 'view':
			$row = db_query("select * from dh_letter where l_id = :l", array(':l' => $letter_id))->fetchAssoc();
			return dh_letters_view($row);
			break;
		case 'preview':
			$row = db_query("select * from dh_letter where l_id = :l and l_center = :c", array(':l' => $letter_id, ':c' => $centre_id))->fetchAssoc();
			return dh_letters_preview($row);
		case 'edit':
			if ( ! dh_letters_access('manage') ) { drupal_access_denied(); return; }
			$row = db_query("select * from dh_letter where l_id = :l", array(':l' => $letter_id))->fetchAssoc();
			return drupal_get_form('dh_letters_form', $row);
			break;
		case 'copy':
			if ( ! dh_letters_access('manage') ) { drupal_access_denied(); return; }
			$row = db_query("select * from dh_letter where l_id = :l", array(':l' => $letter_id))->fetchAssoc();
			if (dh_letter_lc_role($row) !== NULL)
			{
				drupal_set_message(t('"@n" is a long-course letter. It cannot be copied.', array('@n' => $row['l_name'])), 'error');
				drupal_goto("letters/$centre_id");
			}
			return drupal_get_form('dh_letters_form', $row);
			break;
		case 'delete':
			if ( ! dh_letters_access('manage') ) { drupal_access_denied(); return; }
			$res = dh_letter_set_inactive_checked($centre_id, $letter_id, TRUE, $user->uid, !empty($_GET['anyway']));
			if ($res['held'])
				drupal_set_message(dh_letter_warnings_html($res['held'], 'inactive')
					.l(t('Make inactive anyway'), "letters/$centre_id/delete/$letter_id", array('query' => array('anyway' => 1))), 'error');
			elseif ($res['done'])
				drupal_set_message("Letter marked as inactive. It can be made active again from the Inactive Letters list below.");
			else
				drupal_set_message(t('This is a long-course letter. It cannot be made inactive or active.'), 'error');
			drupal_goto("letters/$centre_id");
		case 'restore':
			if ( ! dh_letters_access('manage') ) { drupal_access_denied(); return; }
			$res = dh_letter_set_inactive_checked($centre_id, $letter_id, FALSE, $user->uid, !empty($_GET['anyway']));
			if ($res['held'])
				drupal_set_message(dh_letter_warnings_html($res['held'], 'active')
					.l(t('Make active anyway'), "letters/$centre_id/restore/$letter_id", array('query' => array('anyway' => 1))), 'error');
			elseif ($res['done'])
				drupal_set_message("Letter marked as active.");
			else
				drupal_set_message(t('This is a long-course letter. It cannot be made inactive or active.'), 'error');
			drupal_goto("letters/$centre_id");
		case 'delattach':
			if ( ! dh_letters_access('manage') ) { drupal_access_denied(); return; }
			dh_letter_remove_attachment($centre_id, $letter_id, $user->uid);
			drupal_set_message("Attachment deleted successfully");
			drupal_goto("letters/$centre_id/edit/$letter_id");
		default:
			return dh_letters_listing();
			break;
	}
}

/* TRUE when $letter_id is a letter of $centre_id (active or inactive). letter_id_load only
   checks that the letter exists, so every letters/%centre/<action>/%letter page checks this. */
function dh_letter_in_centre($letter_id, $centre_id)
{
	return (bool) db_query("select 1 from dh_letter where l_id = :l and l_center = :c", array(':l' => $letter_id, ':c' => $centre_id))->fetchField();
}

/* Mark a letter of $centre_id inactive ($inactive TRUE) or active again, as $uid. FALSE when it is
   not that centre's letter or is a long-course letter. The trigger dh_letter_au logs the change. */
function dh_letter_set_inactive($centre_id, $letter_id, $inactive, $uid)
{
	if (!dh_letter_in_centre($letter_id, $centre_id))
		return FALSE;
	// The long-course letters are never made inactive or active from the screens (only an approved script changes them).
	$row = db_query("select l_name, l_event from dh_letter where l_id = :l", array(':l' => $letter_id))->fetchAssoc();
	if (dh_letter_lc_role($row) !== NULL)
		return FALSE;
	db_update('dh_letter')->fields(array('l_deleted' => $inactive ? 1 : 0, 'l_updated' => date('Y-m-d H:i:s'), 'l_updated_by' => $uid))
		->condition('l_id', $letter_id)->condition('l_center', $centre_id)->execute();
	return TRUE;
}

/**
 * Make a letter of $centre_id inactive ($inactive TRUE) or active, as $uid, unless that leaves a
 * status with no letter or makes a Review letter active (inc/letter-coverage.inc) and $anyway is
 * FALSE. Returns array('done' => bool, 'held' => the warnings or NULL): held = not changed
 * because of a warning; done FALSE and held NULL = refused as before (another centre's letter or a
 * long-course letter). Going ahead anyway writes one letter_gap watchdog record.
 */
function dh_letter_set_inactive_checked($centre_id, $letter_id, $inactive, $uid, $anyway)
{
	$w = dh_letter_change_warnings($centre_id, $inactive ? 'inactive' : 'active', $letter_id);
	if (dh_letter_has_warnings($w) && !$anyway)
		return array('done' => FALSE, 'held' => $w);
	$done = dh_letter_set_inactive($centre_id, $letter_id, $inactive, $uid);
	if ($done && dh_letter_has_warnings($w))
		dh_letter_gap_record($centre_id, $letter_id, $inactive ? 'inactive' : 'active', $w);
	return array('done' => $done, 'held' => NULL);
}

/* Remove the attachment of a letter of $centre_id, as $uid. FALSE when it is not that centre's letter. */
function dh_letter_remove_attachment($centre_id, $letter_id, $uid)
{
	if (!dh_letter_in_centre($letter_id, $centre_id))
		return FALSE;
	db_update('dh_letter')->fields(array('l_attachment' => NULL, 'l_updated' => date('Y-m-d H:i:s'), 'l_updated_by' => $uid))
		->condition('l_id', $letter_id)->condition('l_center', $centre_id)->execute();
	return TRUE;
}

/**
 * Save the letter form as $uid: a new letter of $centre_id for 'add' and 'copy', else an edit of
 * letter $id, which must be a letter of $centre_id. Stamps who and when. Returns the letter id, or
 * FALSE when the edited letter is not that centre's. Returns FALSE also when the long-course rules
 * refuse the save (dh_letter_protect).
 */
function dh_letter_save($centre_id, $action, $id, $fields, $uid)
{
	// Long-course letters: locked fields kept, reserved names/statuses refused, [ReviewLink] required (inc/letter-protect.inc).
	list($fields, $error) = dh_letter_protect($centre_id, $action, $id, $fields);
	if ($error !== '')
		return FALSE;
	$now = date('Y-m-d H:i:s');
	$fields['l_updated'] = $now;
	$fields['l_updated_by'] = $uid;
	if ($action == 'add' || $action == 'copy')
	{
		$fields['l_created'] = $now;
		$fields['l_created_by'] = $uid;
		$fields['l_center'] = $centre_id;
		return (int) db_insert('dh_letter')->fields($fields)->execute();
	}
	if (!dh_letter_in_centre($id, $centre_id))
		return FALSE;
	db_update('dh_letter')->fields($fields)->condition('l_id', $id)->condition('l_center', $centre_id)->execute();
	return (int) $id;
}

function dh_letters_listing()
{
	$can_manage = dh_letters_access('manage');
	$centre_id = arg(1);
	drupal_add_css( libraries_get_path("editor"). "/DataTables/datatables.min.css");
	drupal_add_js( libraries_get_path("editor").  "/DataTables/datatables.min.js");

	$q = "select l_id, l_name as 'LetterName', l_event as 'Status', tdc.td_val1 as 'Course Type', l_subject as 'Subject', l_event, l_course_type, l_subject, l_body, l_sms from dh_letter left join dh_type_detail tdc on l_course_type=tdc.td_id where l_center='$centre_id' and l_deleted=0 order by l_event , tdc.td_val1";
	$n_err = 0; $n_warn = 0;
//and a_status='Confirmed' 
	$result = db_query($q);
	$rows = array();
	while( $r = $result->fetchAssoc() )
	{
		unset($rs);

		$lc = dh_letter_lc_role(array('l_name' => $r['LetterName'], 'l_event' => $r['l_event']));
		$rs[] = check_plain($r['LetterName']).($lc !== NULL ? ' '.dh_letter_lc_badge() : '');
		$rs[] = check_plain($r['Status']);
		$rs[] = $r['Course Type']?check_plain($r['Course Type']):"All";
		$rs[] = check_plain($r['Subject']);
		// merge-field check (inc/letter-check.inc): mistakes students would see, and missing combined fields
		$c = dh_letter_check_counts(dh_letter_check($centre_id, $r));
		$bad = $c['error'] + $c['fixed'] + $c['field'];
		if ($bad) $n_err++; elseif ($c['warning']) $n_warn++;
		$rs[] = $bad
			? l(format_plural($bad, '1 to fix', '@count to fix'), "letters/$centre_id/view/".$r['l_id'], array('attributes' => array('class' => array('lc-badge', 'lc-badge-err'))))
			: ($c['warning']
				? l(format_plural($c['warning'], '1 warning', '@count warnings'), "letters/$centre_id/view/".$r['l_id'], array('attributes' => array('class' => array('lc-badge', 'lc-badge-warn'))))
				: '<span class="lc-ok">OK</span>');
		$rs[] = l("View", "letters/$centre_id/view/".$r['l_id'] );
		if ($can_manage)
		{
			$rs[] = l("Edit", "letters/$centre_id/edit/".$r['l_id'] );
			$rs[] = $lc !== NULL ? '' : l("Copy", "letters/$centre_id/copy/".$r['l_id'] );
			$rs[] = $lc !== NULL ? '' : l("Mark Inactive", "letters/$centre_id/delete/".$r['l_id'], array("attributes" => array("class" => array("delete-letter") ,"txt" => $r['LetterName'])));
		}
		$rows[] = array_values($rs);
	}
	$header = $can_manage ? array('Letter Name', 'Status', 'Course Type', 'Subject', 'Merge Fields', 'Action', 'Action', 'Action', 'Action')
	                     : array('Letter Name', 'Status', 'Course Type', 'Subject', 'Merge Fields', 'Action');
	$attributes = array('id' => 'table-letters');
	if ($can_manage)
		$out = '<h2>'.l("Add Letter", "letters/$centre_id/add").' &nbsp;&nbsp;|&nbsp;&nbsp;'.l("Manage Fields", "letter-fields/$centre_id").' &nbsp;&nbsp;|&nbsp;&nbsp;'.l("Back to Dashboard", "centre/".$centre_id).'</h2>';
	else
		$out = '<h2>'.l("Back to Dashboard", "centre/".$centre_id).'</h2>';
	// Which letter DIPI sends for each status and course type (inc/letter-coverage.inc).
	$out .= dh_letter_check_box($centre_id);
	$out .= "<h2>Active Letters</h2>";
	$out .= dh_letter_lc_notice_list();
	if ($n_err || $n_warn)
	{
		$out .= '<div class="lc-summary">';
		if ($n_err)
			$out .= '<p>'.format_plural($n_err, '<strong>1 letter</strong> has merge fields that DIPI cannot fill. Students will see them as written, for example "Dear [firstname]".', '<strong>@count letters</strong> have merge fields that DIPI cannot fill. Students will see them as written, for example "Dear [firstname]".').'</p>';
		if ($n_warn)
			$out .= '<p>'.format_plural($n_warn, '1 letter uses a combined field, like [Time-[CourseType]], without a letter field for every course type you run.', '@count letters use a combined field, like [Time-[CourseType]], without a letter field for every course type you run.').'</p>';
		$out .= '<p>'.t('Click the red or orange label to see what to change.').' <label class="lc-filter"><input type="checkbox" id="lc-only"> '.t('Show only these letters').'</label></p></div>';
	}
	$out .= theme('table', array('header' => $header, 'rows' => $rows, 'attributes' => $attributes));


    $q_d = "select l_id, l_name as 'LetterName', l_event as 'Status', tdc.td_val1 as 'Course Type', l_subject as 'Subject' from dh_letter left join dh_type_detail tdc on l_course_type=tdc.td_id where l_center='$centre_id' and l_deleted=1 order by l_event , tdc.td_val1";
//and a_status='Confirmed'
    $result_d = db_query($q_d);
    $rows_d = array();
    while( $r_d = $result_d->fetchAssoc() )
    {
        unset($rs_d);

        $lc_d = dh_letter_lc_role(array('l_name' => $r_d['LetterName'], 'l_event' => $r_d['Status']));
        $rs_d[] = check_plain($r_d['LetterName']).($lc_d !== NULL ? ' '.dh_letter_lc_badge() : '');
        $rs_d[] = check_plain($r_d['Status']);
        /* was $r['Course Type'] - the active loop's variable, so every row here
           showed the last active letter's course type instead of its own */
        $rs_d[] = $r_d['Course Type']?check_plain($r_d['Course Type']):"All";
        $rs_d[] = check_plain($r_d['Subject']);
        $rs_d[] = l("View", "letters/$centre_id/view/".$r_d['l_id'] );
        if ($can_manage)
            $rs_d[] = $lc_d !== NULL ? '' : l("Mark Active", "letters/$centre_id/restore/".$r_d['l_id'], array("attributes" => array("class" => array("restore-letter") ,"txt" => $r_d['LetterName'])));
        $rows_d[] = array_values($rs_d);
    }
    $header_d = $can_manage ? array('Letter Name', 'Status', 'Course Type', 'Subject', 'Action', 'Action')
                          : array('Letter Name', 'Status', 'Course Type', 'Subject', 'Action');
    $attributes_d = array('id' => 'table-letters-d');
    $out .= "<br><br><h2>Inactive Letters</h2>";
    $out .= $can_manage
        ? "<p>These letters are not in use and will not be sent. They are not deleted - use Mark Active to bring one back.</p>"
        : "<p>These letters are not in use and will not be sent. They are not deleted.</p>";
    $out .= theme('table', array('header' => $header_d, 'rows' => $rows_d, 'attributes' => $attributes_d));
    // Every letter and merge field change of this centre (letter managers only; inc/letter-log.inc).
    $out .= dh_letter_log_section($centre_id);


	//$out .= '<div id="replace-me"></div>';
	$js = '
		(function ($) {
			$(document).ready(function(){
				var lettersTable = $("#table-letters").DataTable();
				$("#lc-only").on("change", function () {
					lettersTable.column(4).search(this.checked ? "to fix|warning" : "", true, false).draw();
				});
                $("#table-letters-d").DataTable();
				$("#table-letters tbody").on("click", ".delete-letter", function () {
					var lname = $(this).attr("txt");
					var r = confirm("Mark the letter "+lname+" as inactive? It will stop being sent, but you can make it active again.");
					if ( r == false )
						return false;
					else
						return true;
				});
                $("#table-letters-d tbody").on("click", ".restore-letter", function () {
                    var lname = $(this).attr("txt");
                    var r = confirm("Mark the letter "+lname+" as active again?");
                    if ( r == false )
                        return false;
                    else
                        return true;
                });
			});

		})(jQuery);

	';
	drupal_add_js($js, 'inline');
	drupal_add_css(drupal_get_path('module', 'dh_manageapp').'/css/manageapp.css');

	return $out;

}

/**
 * Read-only rendering of one letter.
 *
 * Shows the letter as it is stored: the body is displayed as HTML because that
 * is how it is composed and sent, and the [MergeField] tokens are left exactly
 * as written - there is no applicant in this context to substitute them for.
 */
function dh_letters_view($row)
{
	if (!$row)
		return '<p>'.t('Letter not found.').'</p>';

	$centre_id = arg(1);
	drupal_add_css(drupal_get_path('module', 'dh_manageapp').'/css/manageapp.css');

	$course_type = $row['l_course_type']
		? db_query("select td_val1 from dh_type_detail where td_id=:t", array(':t' => $row['l_course_type']))->fetchField()
		: t('All');

	$out  = '<h2>'.l("Back to Manage Letters", "letters/$centre_id").'</h2>';
	if ( dh_letters_access('manage') )
		$out .= '<p><em>Read-only view. '.l("Edit this letter", "letters/$centre_id/edit/".$row['l_id']).' to make changes.</em></p>';
	else
		$out .= '<p><em>'.t('You are viewing this letter. You do not have permission to change it.').'</em></p>';
	if (($lc_key = dh_letter_lc_role($row)) !== NULL)
		$out .= dh_letter_lc_notice_letter($lc_key, FALSE);

	/* metadata */
	$out .= '<table class="letter-view"><tbody>';
	$out .= '<tr><th>'.t('Letter Name').'</th><td>'.check_plain($row['l_name']).'</td></tr>';
	$out .= '<tr><th>'.t('Status').'</th><td>'.check_plain($row['l_event']).'</td></tr>';
	$out .= '<tr><th>'.t('Course Type').'</th><td>'.check_plain($course_type ? $course_type : t('All')).'</td></tr>';
	$out .= '<tr><th>'.t('Subject').'</th><td>'.check_plain($row['l_subject']).'</td></tr>';
	$out .= '</tbody></table>';

	/* merge-field check (inc/letter-check.inc) */
	$problems = dh_letter_check($row['l_center'], $row);
	$c = dh_letter_check_counts($problems);
	$out .= '<div class="lc-box">';
	if ($c['error'] + $c['fixed'] + $c['warning'] + $c['field'] == 0)
		$out .= '<p class="lc-ok-line">'.t('Merge fields: all OK.').'</p>';
	else
	{
		$out .= '<h3>'.t('Merge field check').'</h3>';
		if ($c['error'])
			$out .= '<p>'.t('DIPI cannot fill these, so students see them as written:').'</p>'.dh_letter_problems_html($problems, array('error'));
		if ($c['fixed'])
			$out .= '<p>'.t('These look right but have hidden formatting inside. DIPI removes it when you open this letter in Edit and save it:').'</p>'.dh_letter_problems_html($problems, array('fixed'));
		if ($c['field'])
			$out .= '<p>'.t('These are in your letter fields that this letter uses, so they are fixed in Manage Fields:').'</p>'.dh_letter_problems_html($problems, array('field'));
		if ($c['warning'])
			$out .= dh_letter_problems_html($problems, array('warning'));
		if (dh_letters_access('manage'))
			$out .= '<p>'.l(t('Edit this letter to fix them'), "letters/$centre_id/edit/".$row['l_id']).' &nbsp;|&nbsp; '.l(t('Manage Fields'), "letter-fields/$centre_id").'</p>';
	}
	$out .= '<p>'.l(t('Preview this letter for a course'), "letters/$centre_id/preview/".$row['l_id']).' '.t('(shows it as a student would get it)').'</p>';
	$out .= '</div>';

	/* body - stored and sent as HTML, so shown as HTML; tokens stay literal */
	$out .= '<h3>'.t('Letter Body').'</h3>';
	$out .= '<div class="letter-view-body" style="border:1px solid #ccc;padding:12px;background:#fff;">'
	      . ($row['l_body'] !== '' ? $row['l_body'] : '<em>'.t('(empty)').'</em>')
	      . '</div>';

	/* SMS - plain text */
	if (trim($row['l_sms']) !== '')
	{
		$out .= '<h3>'.t('SMS Text').'</h3>';
		$out .= '<div class="letter-view-sms" style="border:1px solid #ccc;padding:12px;white-space:pre-wrap;">'
		      . check_plain($row['l_sms']).'</div>';
	}

	/* attachment */
	if (trim($row['l_attachment']) !== '')
	{
		$out .= '<h3>'.t('Attachment').'</h3><p>'
		      . l(t('View Attachment'), file_create_url($row['l_attachment'])).'</p>';
	}
	// This letter's Change Log (letter managers only; inc/letter-log.inc).
	$out .= dh_letter_log_section($centre_id, $row['l_id']);

	return $out;
}

/**
 * Preview a letter as a student would get it, for one of the centre's courses. Uses a
 * sample person (no real applicant, nothing is saved or sent) with the course's and
 * centre's real details, and marks in red any field DIPI could not fill.
 */
function dh_letters_preview($row)
{
	if (!$row)
		return '<p>'.t('Letter not found.').'</p>';
	$centre_id = arg(1);
	drupal_add_css(drupal_get_path('module', 'dh_manageapp').'/css/manageapp.css');
	$type = (isset($_GET['type']) && $_GET['type'] == 'Sevak') ? 'Sevak' : 'Student';

	// courses from two months ago onward, or else the last 30; only the letter's course type when it has one
	$args = array(':c' => $centre_id);
	$q = "select c_id, c_name, c_start from dh_course where c_center = :c and c_deleted = 0";
	if ($row['l_course_type'])
	{
		$q .= " and c_course_type = :t";
		$args[':t'] = $row['l_course_type'];
	}
	$courses = db_query($q." and c_start >= curdate() - interval 60 day order by c_start limit 300", $args)->fetchAllAssoc('c_id', PDO::FETCH_ASSOC);
	if (!$courses)
		$courses = array_reverse(db_query($q." order by c_start desc limit 30", $args)->fetchAllAssoc('c_id', PDO::FETCH_ASSOC), TRUE);
	$course_id = (isset($_GET['course']) && isset($courses[$_GET['course']])) ? $_GET['course'] : NULL;
	if (!$course_id)
		foreach ($courses as $id => $c)
		{
			$course_id = $id;
			if ($c['c_start'] >= date('Y-m-d'))
				break;
		}

	$out = '<h2>'.l(t('Back to the letter'), "letters/$centre_id/view/".$row['l_id']).' &nbsp;|&nbsp; '.l(t('Back to Manage Letters'), "letters/$centre_id").'</h2>';
	$out .= '<h3>'.t('Preview: @n', array('@n' => $row['l_name'])).'</h3>';
	if (!$course_id)
		return $out.'<p>'.t('This centre has no course to preview this letter with.').'</p>';

	$opts = '';
	foreach ($courses as $id => $c)
		$opts .= '<option value="'.$id.'"'.($id == $course_id ? ' selected' : '').'>'.check_plain(date('j M Y', strtotime($c['c_start'])).' - '.$c['c_name']).'</option>';
	$out .= '<form method="get" class="lc-preview-form">'
		.'<label>'.t('Course').' <select name="course">'.$opts.'</select></label> '
		.'<label>'.t('For a').' <select name="type"><option value="Student"'.($type == 'Student' ? ' selected' : '').'>'.t('Student').'</option>'
		.'<option value="Sevak"'.($type == 'Sevak' ? ' selected' : '').'>'.t('Server (Sevak)').'</option></select></label> '
		.'<input type="submit" class="form-submit" value="'.t('Show').'"></form>';

	$sample = db_query("select ce.c_id as 'CentreID', ce.c_name as 'a_center', ce.c_phone, ce.c_fax, ce.c_email, ce.c_url, ce.c_address, ce.c_pincode, cco.c_name 'c_country', cci.c_name as 'c_city', cs.s_name as 'c_state', cr.c_name as 'CourseName', cr.c_start, cr.c_end, cr.c_description, td.td_val1 as 'c_course_type_str', cr.c_course_type, '' as 'ct_teacher', ce.c_sms
		from dh_course cr join dh_center ce on cr.c_center=ce.c_id left join dh_country cco on ce.c_country=cco.c_code left join dh_state cs on (ce.c_country=cs.s_country and ce.c_state=cs.s_code) left join dh_city cci on ce.c_city=cci.c_id left join dh_type_detail td on cr.c_course_type=td.td_id
		where cr.c_id = :id", array(':id' => $course_id))->fetchAssoc();
	$sample += array('a_id' => 0, 'a_type' => $type, 'a_f_name' => 'Sample', 'a_m_name' => '', 'a_l_name' => ($type == 'Sevak' ? 'Server' : 'Student'),
		'a_address' => 'Sample address', 'a_zip' => '000000', 'a_mob_country' => '91', 'a_phone_mobile' => '9000000000', 'a_email' => 'sample@example.com', 'a_gender' => 'F',
		'a_dob' => date('Y-m-d', strtotime('-30 years')), 'a_conf_no' => 'SAMPLE', 'a_auth_code' => 'SAMPLE', 'a_login' => 'sample@example.com',
		'a_lang_discourse' => 'English', 'a_city' => 'Sample City', 'a_country' => 'India', 'a_state' => 'Sample State',
		'al_recommending' => 'Sample AT', 'al_area_at' => 'Sample AT');
	// As when sending: the review letter's own link; no link in any other letter; [RAuth] / [AAuth] retired (empty).
	$search = array('[RAuth]' => '', '[AAuth]' => '',
		'[ReviewLink]' => dh_letter_is_at_event($row['l_event']) ? dh_letter_review_link($row['l_event'] == 'A-ATReview' ? 'a' : 'r', 'SAMPLE') : '');
	dh_letter_extra_values(array('prev_reco' => 'Former AT', 'prev_area' => 'Former AT', 'choose_link' => dh_letter_choose_link('SAMPLE')));
	$search = _dh_letter_values($sample, 0, t('(the comment typed when the status is changed)'), $search);
	dh_letter_extra_values(array());
	list($subject, $body, $sms) = _dh_letter_merge($row, $search);
	$unfilled = _dh_letter_unfilled_all($subject, $body, $sms, $search, $centre_id);

	// mark unfilled fields in red (in text only, never inside a tag)
	$mark = function ($text, $is_html) use ($unfilled) {
		// HTML: even pieces are text between tags; plain text: one piece, escaped
		$segs = $is_html ? preg_split('/(<[^>]*>)/', $text, -1, PREG_SPLIT_DELIM_CAPTURE) : array(check_plain($text));
		foreach ($segs as $i => $seg)
			if ($i % 2 == 0)
				foreach ($unfilled as $t)
					$segs[$i] = str_replace(check_plain($t), '<mark class="lc-unfilled">'.check_plain($t).'</mark>', $segs[$i]);
		return implode('', $segs);
	};
	if ($unfilled)
		$out .= '<div class="lc-box lc-box-err"><strong>'.t('Students on this course would see these as written:').'</strong> '.check_plain(implode('  ', $unfilled)).'</div>';
	else
		$out .= '<div class="lc-box lc-box-ok">'.t('All merge fields are filled for this course.').'</div>';

	$out .= '<table class="letter-view"><tbody><tr><th>'.t('Subject').'</th><td>'.$mark($subject, FALSE).'</td></tr></tbody></table>';
	$out .= '<h3>'.t('Letter Body').'</h3><div class="letter-view-body" style="border:1px solid #ccc;padding:12px;background:#fff;">'.$mark($body, TRUE).'</div>';
	if (trim($row['l_sms']) !== '')
		$out .= '<h3>'.t('SMS Text').'</h3><div class="letter-view-sms" style="border:1px solid #ccc;padding:12px;white-space:pre-wrap;">'.$mark($sms, FALSE).'</div>';
	$out .= '<p class="lf-help">'.t('This preview uses a sample person ("Sample @l"). The teacher details field [ATDetails] is empty in a preview.', array('@l' => $sample['a_l_name'])).'</p>';
	return $out;
}

function dh_letters_form($form, &$form_state, $edit_data = array())
{
	$out = '<h2>'.l("Back to Manage Letters", "letters/".arg(1)).'</h2>';
	drupal_add_css(drupal_get_path('module', 'dh_manageapp').'/css/manageapp.css');
	// Load CKEditor directly (like the Search "review comment" editor) instead of
	// binding the body to a filtered text format. This gives us a real WYSIWYG with
	// ACF off (allowedContent:true), so pasted formatting is retained as-is.
	drupal_add_js( libraries_get_path("ckeditor")."/ckeditor.js" );
	$add = 0;
	if (count($edit_data) == 0)
		$add = 1;

	$action = arg(2);
	// Long-course letter being edited? (inc/letter-protect.inc)
	$lc_key = (!$add && $action == 'edit') ? dh_letter_lc_role($edit_data) : NULL;

	// Merge fields as click-to-insert buttons, so nobody has to type (and mistype) them.
	$chips = array('dipi' => '', 'centre' => '');
	foreach (dh_letter_known_fields(arg(1)) as $tok => $src)
		$chips[$src] .= '<a href="#" class="merge-field-link lf-chip">'.check_plain($tok).'</a> ';
	if ($lc_key !== NULL && dh_letter_lc_is_review($lc_key))
		$chips['dipi'] .= '<a href="#" class="merge-field-link lf-chip">[ReviewLink]</a> ';
	$merge_block = '<p class="lf-help">'.t('Click a field to put it where your cursor is, in the Subject, Letter Body or SMS Text. Square brackets [ ] are only for merge fields: for ordinary text use round brackets ( ).').'</p>'
		.'<input type="text" id="lf-filter" class="form-text" placeholder="'.t('Find a field').'" autocomplete="off">'
		.'<div class="lf-group"><div class="lf-title">'.t('DIPI fields').'</div>'.$chips['dipi'].'</div>'
		.'<div class="lf-group"><div class="lf-title">'.t("Your centre's fields").' &nbsp;'.l(t('Manage Fields'), 'letter-fields/'.arg(1), array('attributes' => array('target' => '_blank'))).'</div>'
		.($chips['centre'] !== '' ? $chips['centre'] : '<em>'.t('none').'</em>').'</div>'
		.'<p class="lf-help">'.t('Combined field: put [CourseType] or [ApplicantType] inside another field, for example [Time-[CourseType]]. For a 10 Day course DIPI then uses your field [Time-10 Day Course], so you need one such field for every course type you run.').'</p>';
	$q = "select td_key, td_val1 from dh_type_detail where td_type='COURSE-SYSTEM-STATUS'";
	$system_statuses = db_query($q)->fetchAllKeyed();


	$q = "select td_key, td_key from dh_type_detail where td_type='COURSE-STATUS'";
	$statuses = db_query($q)->fetchAllKeyed();
	$statuses[''] = 'Choose';
	$statuses[$system_statuses['STATUS-CONFIRMED']] = $system_statuses['STATUS-CONFIRMED'];
	$statuses[$system_statuses['STATUS-CANCELLED']] = $system_statuses['STATUS-CANCELLED'];
	$statuses[$system_statuses['STATUS-RECONFIRMATION']] = $system_statuses['STATUS-RECONFIRMATION'];
	$statuses[$system_statuses['STATUS-RECEIVED']] = $system_statuses['STATUS-RECEIVED'];
	$statuses[$system_statuses['STATUS-LEFT']] = $system_statuses['STATUS-LEFT'];
	$statuses[$system_statuses['STATUS-CLARIFICATIONRESPONSE']] = $system_statuses['STATUS-CLARIFICATIONRESPONSE'];	
	$statuses[$system_statuses['STATUS-EXPECTED']] = $system_statuses['STATUS-EXPECTED'];
	$statuses[$system_statuses['STATUS-CUSTOM']] = $system_statuses['STATUS-CUSTOM'];
	$statuses[$system_statuses['STATUS-ATTENDED']] = $system_statuses['STATUS-ATTENDED'];

	$q = "select td_key, td_val1 from dh_type_detail where td_type='COURSE-LC-STATUS'";
	$status_lc = db_query($q)->fetchAllKeyed();
	foreach ($status_lc as $key => $value) {
		$statuses[$key] = $value;
	}

	// A letter keeps showing its own status when it is not in the list (e.g. LC Automatic, which only the automatic LC
	// letters have and nobody can choose: inc/letter-protect.inc).
	if (!$add && isset($edit_data['l_event']) && $edit_data['l_event'] !== '' && !isset($statuses[$edit_data['l_event']]))
		$statuses[$edit_data['l_event']] = $edit_data['l_event'];

	$q = "select td_id, td_val1 from dh_type_detail where td_type='COURSE-TYPE'";
	$course_types = db_query($q)->fetchAllKeyed();
	$course_types['0'] = 'All';

	$form['#attributes'] = array('class' => array('container-inline')); 
	$form['a'] = array('#markup' => $out);
	$form['b'] = array('#type' => 'fieldset', '#title' => 'Merge Fields', '#collapsed' => false, '#collapsible' => true, '#weight' => 3.5,
		'#attributes' => array('class' => array('lf-fieldset')));
	$form['b']['a'] = array('#markup' => $merge_block);
 	//$form[$group] = array('#type' => 'fieldset', '#title' => 'Personal Information',  '#collapsible' => true, '#collapsed' => false);
	$form['l_name'] = array('#title' => 'Letter Name', '#type' => 'textfield', '#size' => '50', '#weight' => 1, 
		'#default_value' => ($add || $action =="copy")?'':$edit_data['l_name'], '#required' => 1,  );
	$form['l_event'] = array('#title' => 'Status', '#type' => 'select', '#weight' => 2, 
		'#default_value' => $add?'':$edit_data['l_event'], '#options' => $statuses, '#required' => 1,  );
	$form['l_course_type'] = array('#title' => 'Course Type', '#type' => 'select',  '#weight' => 2, 
		'#default_value' => $add?'0':$edit_data['l_course_type'], '#options' => $course_types, '#required' => 0,  );
	$form['l_subject'] = array('#title' => 'Subject', '#type' => 'textfield', '#size' => 120,  '#weight' => 3, 
		'#default_value' => $add?'':$edit_data['l_subject'], '#required' => 1,  );
	// Plain textarea; CKEditor is attached to it manually in the inline JS below.
	$form['l_body'] = array('#title' => 'Letter Body', '#type' => 'textarea', '#rows' => '20', '#cols' => 125, '#weight' => 4,
		'#default_value' => $add?'':$edit_data['l_body'], '#required' => 1,  );
	$form['l_sms'] = array('#title' => 'SMS Text', '#type' => 'textarea', '#mutliple' => 1 , '#rows' => '3', '#cols' => 125, '#weight' => 5, 
		'#default_value' => $add?'':$edit_data['l_sms'], '#required' => 0,  );
	// Long-course letter: DIPI finds it by name, status and course type, so those are read-only; the server keeps them anyway (dh_letter_save).
	if ($lc_key !== NULL)
	{
		foreach (array('l_name', 'l_event', 'l_course_type') as $col)
		{
			$form[$col]['#disabled'] = TRUE;
			$form[$col]['#description'] = t('Locked: DIPI finds this letter by this.');
		}
		$form['lc_notice'] = array('#markup' => dh_letter_lc_notice_letter($lc_key, TRUE), '#weight' => 0.5);
	}

	$attach_link = '';
	if (!$add)
		if ( isset($edit_data['l_attachment']))
		{
			$attach_link = l( "View Attachment" , file_create_url($edit_data['l_attachment']))."  |  ".l( "Delete Attachment" , "letters/".arg(1)."/delattach/".arg(3), array("attributes" => array('id' => array("delete-letter-attachment"))));
		}
	$form['l_attachment'] = array('#title' => 'Attachment', '#type' => 'file', '#weight' => 5, 
		'#default_value' => '' , '#required' => 0, '#description' => $add?'':$attach_link  );

	if ($action == 'edit')
		$action_sub = 'Update Letter';
	else
		$action_sub = 'Add Letter';

	// Letter warnings: when the posted change leaves a status with no letter, or maps the letter
	// to Review, validation holds the save until this is ticked (inc/letter-coverage.inc).
	if (!empty($form_state['input']['l_event']) && dh_letter_has_warnings(_dh_letters_form_warnings($form_state['input'])))
		$form['l_gap_ok'] = array('#type' => 'checkbox', '#title' => t('Save anyway'), '#weight' => 99,
			'#description' => t('Tick this only if the change above is what you want.'));
	$form['sub'] = array('#type' => 'submit', '#value' => $action_sub, '#weight' => 100);
	// This letter's Change Log, below the save button (letter managers only; inc/letter-log.inc).
	if ($action == 'edit' && !empty($edit_data['l_id']))
		$form['change_log'] = array('#markup' => dh_letter_log_section(arg(1), $edit_data['l_id']), '#weight' => 110);

	drupal_add_js('
		(function ($) {
			$(document).ready(function(){

				// Manually attach CKEditor to the letter body textarea. allowedContent:true
				// disables the Advanced Content Filter, so pasted formatting is kept as-is
				// (nothing stripped). CKEditor syncs back to the textarea on form submit.
				if (window.CKEDITOR) {
					if (CKEDITOR.instances["edit-l-body"]) { CKEDITOR.instances["edit-l-body"].destroy(true); }
					CKEDITOR.replace("edit-l-body", {
						allowedContent: true,
						height: 380,
						resize_enabled: true,
						pasteFromWordRemoveFontStyles: false,
						pasteFromWordRemoveStyles: false,
						// Enable "Upload" tab in the Image dialog + drag-drop/paste image upload.
						filebrowserImageUploadUrl: "/letters/'.arg(1).'/image-upload",
						uploadUrl: "/letters/'.arg(1).'/image-upload",
						filebrowserUploadMethod: "xhr",
						// Full toolbar: every document-editing button this CKEditor build ships.
						toolbar: [
							{ name: "document", items: ["Source","-","Preview","Print","-","Templates"] },
							{ name: "clipboard", items: ["Cut","Copy","Paste","PasteText","PasteFromWord","-","Undo","Redo"] },
							{ name: "editing", items: ["Find","Replace","-","SelectAll"] },
							{ name: "basicstyles", items: ["Bold","Italic","Underline","Strike","Subscript","Superscript","-","CopyFormatting","RemoveFormat"] },
							{ name: "paragraph", items: ["NumberedList","BulletedList","-","Outdent","Indent","-","Blockquote","CreateDiv","-","JustifyLeft","JustifyCenter","JustifyRight","JustifyBlock","-","BidiLtr","BidiRtl","Language"] },
							{ name: "links", items: ["Link","Unlink","Anchor"] },
							{ name: "insert", items: ["Image","Table","HorizontalRule","PageBreak","SpecialChar","Smiley"] },
							"/",
							{ name: "styles", items: ["Styles","Format","Font","FontSize"] },
							{ name: "colors", items: ["TextColor","BGColor"] },
							{ name: "tools", items: ["Maximize","ShowBlocks","-","About"] }
						]
					});
				}

				// Insert a merge field where the cursor was: Subject, SMS Text or the letter body.
				var lfTarget = "body";
				$("#edit-l-subject").on("focus", function () { lfTarget = "subject"; });
				$("#edit-l-sms").on("focus", function () { lfTarget = "sms"; });
				if (window.CKEDITOR && CKEDITOR.instances["edit-l-body"]) {
					CKEDITOR.instances["edit-l-body"].on("focus", function () { lfTarget = "body"; });
				}
				function lfInsertPlain($txt, txtToAdd) {
					var el = $txt[0], pos = (typeof el.selectionStart == "number") ? el.selectionStart : el.value.length;
					var end = (typeof el.selectionEnd == "number") ? el.selectionEnd : pos;
					el.value = el.value.substring(0, pos) + txtToAdd + el.value.substring(end);
					el.focus();
					el.selectionStart = el.selectionEnd = pos + txtToAdd.length;
				}
				$(".merge-field-link").click(function(){
					var txtToAdd = $(this).text();
					if (lfTarget == "subject") {
						lfInsertPlain($("#edit-l-subject"), txtToAdd);
					} else if (lfTarget == "sms") {
						lfInsertPlain($("#edit-l-sms"), txtToAdd);
					} else if (window.CKEDITOR && CKEDITOR.instances["edit-l-body"]) {
						CKEDITOR.instances["edit-l-body"].insertText(txtToAdd);
						CKEDITOR.instances["edit-l-body"].focus();
					} else {
						lfInsertPlain($("#edit-l-body"), txtToAdd);
					}
					return false;
				});
				$("#lf-filter").on("input", function () {
					var q = this.value.toLowerCase();
					$(".lf-chip").each(function () { $(this).toggle($(this).text().toLowerCase().indexOf(q) >= 0); });
				}).on("keydown", function (e) { if (e.which == 13) { e.preventDefault(); } });

				// "Fix these for me" on the save error: apply the suggested fixes in the form, then the user saves again.
				$(document).on("click", ".lc-fix-btn", function () {
					var fixes = [], done = 0, left = 0;
					try { fixes = JSON.parse(decodeURIComponent(escape(window.atob($(this).attr("data-fixes"))))); } catch (e) {}
					var ed = (window.CKEDITOR && CKEDITOR.instances["edit-l-body"]) ? CKEDITOR.instances["edit-l-body"] : null;
					var body = ed ? ed.getData() : $("#edit-l-body").val();
					var plain = { subject: $("#edit-l-subject"), sms: $("#edit-l-sms") };
					$.each(fixes, function (i, f) {
						if (f.part == "body") {
							if (body.indexOf(f.from) >= 0) { body = body.split(f.from).join(f.to); done++; } else { left++; }
						} else if (plain[f.part]) {
							var v = plain[f.part].val();
							if (v.indexOf(f.from) >= 0) { plain[f.part].val(v.split(f.from).join(f.to)); done++; } else { left++; }
						}
					});
					if (ed) { ed.setData(body); } else { $("#edit-l-body").val(body); }
					$(this).replaceWith("<strong class=\"lc-fix-done\">" + done + " " + Drupal.t("fixed.") + (left ? " " + left + " " + Drupal.t("could not be fixed automatically, please correct by hand.") : "") + " " + Drupal.t("Check the letter, then click the button at the bottom to save.") + "</strong>");
					return false;
				});
				$("#delete-letter-attachment").click(function () {
					var r = confirm("Are you sure you want to delete the attachment ?");
					if ( r == false )
						return false;
					else
						return true;
				});
			});

		})(jQuery);


		', 'inline');
	return $form;
}

/**
 * Merge-field check on save (inc/letter-check.inc). Hidden formatting inside a field is
 * removed; clear mistakes stop the save, with a button that applies the suggested fixes;
 * missing letter fields for combined fields are shown as a warning after saving.
 */
function _dh_letters_form_check_fields($form, &$form_state, $centre_id)
{
	$in = &$form_state['input'];
	$letter = array();
	foreach (array('l_event', 'l_course_type', 'l_subject', 'l_body', 'l_sms') as $k)
		$letter[$k] = isset($in[$k]) ? (string) $in[$k] : '';
	$problems = dh_letter_check($centre_id, $letter);

	$fixed = 0;
	foreach (array('subject' => 'l_subject', 'body' => 'l_body', 'sms' => 'l_sms') as $part => $k)
	{
		$new = dh_letter_apply_fixes($letter[$k], $problems, $part);
		if ($new !== $letter[$k])
		{
			$in[$k] = $new;
			form_set_value($form[$k], $new, $form_state);
		}
	}
	$counts = dh_letter_check_counts($problems);
	$form_state['lc_fixed'] = $counts['fixed'];
	$form_state['lc_warnings'] = array_filter($problems, function ($p) { return $p['level'] == 'warning' || $p['level'] == 'field'; });

	$errors = array_filter($problems, function ($p) { return $p['level'] == 'error'; });
	if (!$errors)
		return;
	$fixes = array();
	foreach ($errors as $p)
		if ($p['fix'] !== NULL)
			$fixes[] = array('part' => $p['part'], 'from' => $p['raw'], 'to' => $p['fix']);
	$msg = '<strong>'.t('The letter was not saved. Students would see these as written, because DIPI fills a merge field only when it is exactly right:').'</strong>'
		.dh_letter_problems_html($errors, array('error'));
	if ($fixes)
		// a link, not a <button>: the theme's message filter removes <button> tags
		// the fixes travel as base64 JSON: the message filter mangles quotes inside attributes
		$msg .= '<a href="#" class="lc-fix-btn" role="button" data-fixes="'.base64_encode(json_encode($fixes)).'">'
			.format_plural(count($fixes), 'Fix the 1 with a suggestion for me', 'Fix the @count with a suggestion for me').'</a>';
	$parts = array('subject' => 'l_subject', 'body' => 'l_body', 'sms' => 'l_sms');
	$first = TRUE;
	foreach ($parts as $part => $k)
		foreach ($errors as $p)
			if ($p['part'] == $part)
			{
				form_set_error($k, $first ? $msg : '');
				$first = FALSE;
				break;
			}
}

/**
 * Sanitise an uploaded file's base name (without extension) for safe on-disk
 * storage: strip any path parts, replace anything outside [A-Za-z0-9_-] with
 * "_", cap the length, and trim stray separators. Returns $fallback when nothing
 * usable remains (e.g. a name made entirely of spaces or unicode). Shared by the
 * letter-body image upload and the letter attachment.
 */
function _dh_letter_safe_basename($name, $fallback = 'file', $maxlen = 60)
{
	$base = preg_replace('/[^A-Za-z0-9_-]/', '_', pathinfo($name, PATHINFO_FILENAME));
	$base = trim(substr($base, 0, $maxlen), '_-');
	return $base === '' ? $fallback : $base;
}

/* Letter warnings (inc/letter-coverage.inc) for the posted letter form and the URL's action (add, copy or edit). */
function _dh_letters_form_warnings($input)
{
	$action = arg(2);
	$fields = array();
	foreach (array('l_event', 'l_course_type', 'l_name', 'l_subject') as $k)
		if (isset($input[$k]))
			$fields[$k] = $input[$k];
	return dh_letter_change_warnings(arg(1), $action, $action == 'edit' ? arg(3) : '', $fields);
}

function dh_letters_form_validate($form, &$form_state)
{
	$centre_id = arg(1);
	// Long-course letter rules (inc/letter-protect.inc): show the reason instead of saving.
	$in = $form_state['input'];
	$probe = array('l_body' => isset($in['l_body']) ? $in['l_body'] : '');
	foreach (array('l_name', 'l_event', 'l_course_type') as $col)
		if (isset($in[$col]))
			$probe[$col] = $in[$col];
	list($lc_fields, $lc_error) = dh_letter_protect($centre_id, arg(2), arg(2) == 'edit' ? arg(3) : '', $probe);
	// Locked LC values (stored ones for an LC letter) go back into the input, so the merge-field check, the attachment name and submit use them.
	foreach (array('l_name', 'l_event', 'l_course_type') as $col)
		if (isset($lc_fields[$col]))
			$form_state['input'][$col] = $lc_fields[$col];
	if ($lc_error !== '')
		form_set_error(strpos($lc_error, '[ReviewLink]') !== FALSE ? 'l_body' : 'l_name', $lc_error);
	_dh_letters_form_check_fields($form, $form_state, $centre_id);
	// Letter warnings (inc/letter-coverage.inc): held unless "Save anyway" is ticked.
	$gap_w = _dh_letters_form_warnings($form_state['input']);
	if (dh_letter_has_warnings($gap_w))
	{
		if (empty($form_state['input']['l_gap_ok']))
			form_set_error('l_gap_ok', dh_letter_warnings_html($gap_w, 'save'));
		else
			$form_state['dh_letter_anyway'] = $gap_w;
	}

	// Accept the common document + image types people actually attach. Modern
	// formats (jpeg, png, xlsx, doc) were missing before, which caused most of
	// the "failed" uploads.
	$validators = array('file_validate_extensions' => array('pdf doc docx xls xlsx jpg jpeg png gif'));

	$file = file_save_upload('l_attachment', $validators);

	// file_save_upload() returns: a file object on success; FALSE when a file was
	// sent but failed validation (it has already set a specific error, e.g. wrong
	// extension / too large); NULL when no file was chosen. Only proceed on a real
	// object -- the old isset() check let FALSE through and masked the real error
	// with a generic "Failed to write" message.
	if ($file)
	{
		$dir = 'private:///letters/'.$centre_id;
		if (!file_prepare_directory($dir, FILE_CREATE_DIRECTORY))
		{
			form_set_error('l_attachment', t('Could not prepare the attachment folder.'));
			return;
		}

		// Build a safe destination: sanitised status prefix + sanitised base name +
		// the original (already validated) extension. Avoids spaces/unicode/special
		// chars breaking the stored path or the download URL.
		$info  = pathinfo($file->filename);
		$ext   = isset($info['extension']) ? strtolower($info['extension']) : '';
		$event = _dh_letter_safe_basename($form_state['input']['l_event'], 'letter');
		$base  = _dh_letter_safe_basename($file->filename, 'attachment');
		$dest  = $dir.'/'.$event.'-'.$base.($ext !== '' ? '.'.$ext : '');

		if ($file = file_move($file, $dest, FILE_EXISTS_RENAME))
		{
			$form_state['storage']['file'] = $file;
		}
		else
		{
			form_set_error('l_attachment', t('Failed to write the uploaded file.'));
		}
	}
}

function dh_letters_form_submit($form, &$form_state)
{
	global $user;
	$centre_id = arg(1);
	$input = $form_state['input'];
	$action = arg(2);
	$id = '';
	if ( $action == 'edit' )
		$id = arg(3);

	$fields['l_name'] = isset($input['l_name']) ? $input['l_name'] : NULL;
	$fields['l_event'] = isset($input['l_event']) ? $input['l_event'] : NULL;
	//if ( $input['l_course_type'])
	$fields['l_course_type'] = isset($input['l_course_type']) ? $input['l_course_type'] : NULL;
	$fields['l_subject'] = $input['l_subject'];
	$fields['l_body'] = $input['l_body'];
	$fields['l_sms'] = $input['l_sms'];

	$fname = '';
	if ( isset($form_state['storage']) && isset($form_state['storage']['file']) )
	{
	    $file = $form_state['storage']['file'];
		$temp = pathinfo($file->filename);
		$ext = $temp['extension'];
	    unset($form_state['storage']['file']);
	    $file->status = FILE_STATUS_PERMANENT;
	    // Save file status.
	    file_save($file);
	    $fname = $file->uri;
	    /*
		$ret = s3_put_file(variable_get('s3_bucket_name', ''), str_replace("private:///", '', $file->uri), str_replace("private:///", '', $file->uri));	    
		if (!$ret['success'])
			watchdog('S3Letters', $ret['message']);
		*/
		$fields['l_attachment'] = $fname;

	}


	$saved_id = dh_letter_save($centre_id, $action, $id, $fields, $user->uid);
	if ($saved_id === FALSE)
	{
		drupal_set_message(t('Letter not found.'), 'error');
		drupal_goto("letters/$centre_id");
	}
	if (!empty($form_state['dh_letter_anyway']))
		dh_letter_gap_record($centre_id, $saved_id, $action, $form_state['dh_letter_anyway']);

	if($action == "copy") $action = "copi";
	drupal_set_message("Letter ${action}ed successfully ");
	if (!empty($form_state['lc_fixed']))
		drupal_set_message(format_plural($form_state['lc_fixed'], 'DIPI removed hidden formatting from inside 1 merge field, so it will now be filled.', 'DIPI removed hidden formatting from inside @count merge fields, so they will now be filled.'));
	if (!empty($form_state['lc_warnings']))
		drupal_set_message(t('Please check this letter:').dh_letter_problems_html($form_state['lc_warnings'], array('field', 'warning'))
			.l(t('Open Manage Fields'), "letter-fields/$centre_id"), 'warning');
	drupal_goto("letters/$centre_id");
}

/**
 * CKEditor image-upload endpoint for the letter body.
 *
 * Receives an XHR upload from CKEditor's uploadimage/filebrowser plugins,
 * validates it is a real image, stores it under the public files dir, and
 * returns the JSON CKEditor expects: {uploaded:1, fileName, url} on success,
 * {uploaded:0, error:{message}} on failure.
 */
function dh_letter_image_upload()
{
	drupal_add_http_header('Content-Type', 'application/json; charset=utf-8');

	$fail = function ($msg) {
		print drupal_json_encode(array('uploaded' => 0, 'error' => array('message' => $msg)));
		drupal_exit();
	};

	if ( empty($_FILES['upload']) || !isset($_FILES['upload']['tmp_name']) || $_FILES['upload']['error'] != UPLOAD_ERR_OK )
		$fail(t('No file was uploaded.'));

	// Make sure tmp_name is a genuine PHP upload, not a crafted local path.
	if ( !drupal_is_cli() && !is_uploaded_file($_FILES['upload']['tmp_name']) )
		$fail(t('Invalid upload.'));

	$upload = $_FILES['upload'];

	// Validate by CONTENT, not the client-supplied name: the real image type
	// decides both acceptance and the stored extension. This keeps odd names
	// (spaces, no extension, unicode, path parts) safe and the stored file type
	// honest (a script disguised with an image name can never be saved runnable).
	$info = @getimagesize($upload['tmp_name']);
	if ( $info === FALSE )
		$fail(t('The uploaded file is not a valid image.'));

	$type_ext = array(IMAGETYPE_JPEG => 'jpg', IMAGETYPE_PNG => 'png', IMAGETYPE_GIF => 'gif');
	if ( !isset($type_ext[$info[2]]) )
		$fail(t('Only JPG, PNG and GIF images are allowed.'));
	$ext = $type_ext[$info[2]];

	if ( $upload['size'] > 5 * 1024 * 1024 )
		$fail(t('Image is too large (max 5 MB).'));

	$dir = 'public://letters/images';
	if ( !file_prepare_directory($dir, FILE_CREATE_DIRECTORY) )
		$fail(t('Could not prepare the upload directory.'));

	// Readable display name (see _dh_letter_safe_basename); falls back to "image".
	$base = _dh_letter_safe_basename($upload['name'], 'image');
	$dest = $dir . '/' . $base . '-' . uniqid() . '.' . $ext;
	$saved = file_unmanaged_save_data(file_get_contents($upload['tmp_name']), $dest, FILE_EXISTS_RENAME);
	if ( !$saved )
		$fail(t('Failed to save the uploaded image.'));

	print drupal_json_encode(array(
		'uploaded' => 1,
		'fileName' => drupal_basename($saved),
		'url' => file_create_url($saved),
	));
	drupal_exit();
}

/**
 * Delete letter-body images that no letter references any more (janitor).
 *
 * Images uploaded via the letter WYSIWYG are stored, unmanaged, under
 * public://letters/images and are referenced only by <img src> URLs inside
 * dh_letter.l_body. When an image is removed from a letter (or the letter row
 * is hard-deleted) the file is left behind. This scans that directory and
 * removes any file whose name appears in no letter body. Files modified within
 * the last $grace_hours are skipped, so a freshly-uploaded image whose letter
 * has not been saved yet is never swept away. Soft-deleted letters (l_deleted=1)
 * still keep their row, so their images are preserved (safe for restore).
 *
 * @return array ('scanned','deleted','kept','files')
 */
function dh_letter_cleanup_orphan_images($grace_hours = 24, $verbose = FALSE)
{
	$stats = array('scanned' => 0, 'deleted' => 0, 'kept' => 0, 'files' => array());
	$dir = 'public://letters/images';
	$realdir = drupal_realpath($dir);
	if ( !$realdir || !is_dir($realdir) )
		return $stats;

	$handle = opendir($realdir);
	if ( !$handle )
		return $stats;

	$cutoff = REQUEST_TIME - ($grace_hours * 3600);

	while ( ($entry = readdir($handle)) !== FALSE )
	{
		if ( $entry === '.' || $entry === '..' || $entry === '.htaccess' )
			continue;
		$path = $realdir . '/' . $entry;
		if ( !is_file($path) )
			continue;

		$stats['scanned']++;

		// Grace period: leave a just-uploaded file whose letter may not be saved yet.
		if ( filemtime($path) > $cutoff )
		{
			$stats['kept']++;
			continue;
		}

		// Referenced by any letter body? db_like() escapes _ and % in the name.
		$referenced = (bool) db_query_range(
			"SELECT 1 FROM dh_letter WHERE l_body LIKE :pat",
			0, 1,
			array(':pat' => '%' . db_like($entry) . '%')
		)->fetchField();

		if ( $referenced )
		{
			$stats['kept']++;
			continue;
		}

		if ( file_unmanaged_delete($dir . '/' . $entry) )
		{
			$stats['deleted']++;
			$stats['files'][] = $entry;
			if ( $verbose )
				echo "Deleted orphan image: $entry\n";
		}
	}
	closedir($handle);

	if ( $stats['deleted'] > 0 )
		watchdog('LetterImageCleanup', 'Removed @d orphan letter image(s); kept @k, scanned @s.',
			array('@d' => $stats['deleted'], '@k' => $stats['kept'], '@s' => $stats['scanned']), WATCHDOG_NOTICE);

	return $stats;
}

function dh_manage_letter_fields()
{
	drupal_add_library('system', 'ui.core');
	drupal_add_library('system', 'ui.dialog');
	drupal_add_library('system', 'ui.datepicker');
	drupal_add_css( libraries_get_path("editor"). "/DataTables/datatables.min.css");
	drupal_add_js( libraries_get_path("editor").  "/DataTables/datatables.min.js");

	$js = '
		var editor;
		(function ($) {
			function load_editor()
			{
				editor = new $.fn.dataTable.Editor({ 
				    ajax: {url: "/letter-fields/handler/'.arg(1).'", type: "POST"},
					table: "#letter-fields-table",
				    fields: [
				        { name: "dh_letter_fields.lf_name", label: "Field Name", type: "text" },
				        { name: "dh_letter_fields.lf_value", label:  "Field Value", type: "textarea" }, 
				        { name: "dh_letter_fields.lf_deleted", type: "hidden" },

				    ]
				});


				var table = $("#letter-fields-table").DataTable( {
				    ajax: "/letter-fields/handler/'.arg(1).'",
				    dom: "Bfrtip",
					columns: [
						{ data: "dh_letter_fields.lf_name"  },
						{ data: "dh_letter_fields.lf_value" },
					],
				    select: true,
				    buttons: [
				        { extend: "create", editor: editor },
				        { extend: "edit",   editor: editor },
			            {
			                extend: "selected",
			                text: "Delete",
			                action: function ( e, dt, node, config ) {
			                    var rows = table.rows( {selected: true} ).indexes();
			 
			                    editor
			                        .hide( editor.fields() )
			                        .one( "close", function () {
			                            setTimeout( function () { // Wait for animation
			                                editor.show( editor.fields() );
			                            }, 500 );
			                        } )
			                        .edit( rows, {
			                            title: "Delete",
			                            message: rows.length === 1 ?
			                                "Are you sure you wish to delete this row?" :
			                                "Are you sure you wish to delete these "+rows.length+" rows",
			                            buttons: "Delete"
			                        } )
			                        .val( "dh_letter_fields.lf_deleted", 1 );
			                }
			            }
				    ]
				});

			}



			$(document).ready(function(){
				load_editor();
			});
		})(jQuery);
	';
	drupal_add_js($js, 'inline');

	$out = '<h2>'.l("Back to Manage Letters", "letters/".arg(1)).'</h2>';
	$out .= '<table id="letter-fields-table">
				<thead>
					<tr>
						<th>Field Name</th>
						<th>Field Value</th>
					</tr>
				</thead>

	</table>';
	return $out;

}

function dh_manage_letter_fields_handler()
{
	global $user;
	include_once "sites/all/libraries/editor/php/DataTables.php";
	dh_letter_fields_editor($db, arg(2), $user->uid)->process( $_POST )->json();
	exit;
}

/**
 * The Editor behind the Manage Fields page of $centre_id, saving as $uid (lf_updated_by; the trigger
 * dh_letter_fields_au logs the change). The Editor saves an edit by row id only, so the validator
 * refuses a field that is not this centre's. Returns the Editor, not yet processed.
 */
function dh_letter_fields_editor($db, $centre_id, $uid)
{
	// lf_deleted is 1 only when the browser sent exactly 1 (spaces around it are ignored); anything else is 0.
	// The same function decides what is checked and what is stored, so the two cannot differ ('00', ' 0', '0.0', an array).
	$flag = function ($val) {
		return (is_scalar($val) && trim((string) $val) === '1') ? 1 : 0;
	};
	// A field is "deleted" by an EDIT that sets lf_deleted = 1: don't block that on the name/value rules.
	// A create never counts as deleting, so a new field always passes the name and value rules.
	$deleting = function ($data, $host) use ($flag) {
		if (!isset($host['action']) || $host['action'] !== 'edit')
			return false;
		return isset($data['dh_letter_fields']['lf_deleted']) && $flag($data['dh_letter_fields']['lf_deleted']) === 1;
	};
	$editor = \DataTables\Editor::inst( $db, 'dh_letter_fields', 'lf_id' ); 
	 $editor->fields( \DataTables\Editor\Field::inst( 'dh_letter_fields.lf_name' )
   	        ->validator( \DataTables\Editor\Validate::notEmpty( \DataTables\Editor\ValidateOptions::inst()
                ->message( 'Field Name is required' )
            ) )
            ->setFormatter( function ($val) { return trim($val); } )
            // the name is used as [Name] in letters: no brackets, no clash with DIPI's or the centre's other fields
            ->validator( function ($val, $data, $field, $host) use ($centre_id, $deleting) {
                if ($deleting($data, $host))
                    return true;
                $name = trim($val);
                if (!preg_match('#^[A-Za-z0-9][A-Za-z0-9 _./()\-]*$#', $name))
                    return 'Use only letters, numbers, spaces and - _ . / ( ) in the name. Do not type the square brackets: write Footer, not [Footer].';
                if (in_array('['.$name.']', array_merge(_dh_letter_builtin_fields(), array_keys(dh_letter_at_only_fields()), array_keys(dh_letter_retired_fields()))))
                    return 'DIPI already has a field ['.$name.']. Please choose another name.';
                $dup = db_query("select count(*) from dh_letter_fields where lf_center = :c and lf_deleted = 0 and lf_name = :n and lf_id <> :id",
                    array(':c' => $centre_id, ':n' => $name, ':id' => (int) $host['id']))->fetchField();
                return $dup ? 'Your centre already has a field with this name.' : true;
            } ),
	    \DataTables\Editor\Field::inst( 'dh_letter_fields.lf_value' )
   	        ->validator( \DataTables\Editor\Validate::notEmpty( \DataTables\Editor\ValidateOptions::inst()
                ->message( 'Field Value is required' )
            ) )
            // the value may use other merge fields: same rules as a letter
            ->validator( function ($val, $data, $field, $host) use ($centre_id, $deleting) {
                if ($deleting($data, $host))
                    return true;
                $msgs = array();
                foreach (dh_letter_check($centre_id, array('lf_value' => $val)) as $p)
                    if ($p['level'] == 'error')
                        $msgs[] = $p['msg'];
                return $msgs ? implode(' ', $msgs) : true;
            } ),
	    \DataTables\Editor\Field::inst( 'dh_letter_fields.lf_deleted' )
	    	->setFormatter( function ($val) use ($flag) { return $flag($val); } ),
	    // who saved it (create and edit); never sent to the browser
	    \DataTables\Editor\Field::inst( 'dh_letter_fields.lf_updated_by' )
	    	->get( false )
	    	->setValue( $uid ),
	    \DataTables\Editor\Field::inst( 'dh_letter_fields.lf_center' )
	    	->setValue( $centre_id )
	    )
    ->pkey('lf_id')
    ->on( 'preRemove', function() { return false; })
    // Allow only the actions this page uses. The Editor sends any action other than exactly
    // upload/remove to its create-or-edit code and saves an edit by row id only, so an odd action
    // value (Edit, editx, an array, an explicit read) would update another centre's field and the
    // forced lf_center would move it here. A read is a request with no action at all.
    // An edit (also Remove, which sets lf_deleted) must name only fields of this centre.
    ->validator( function ( $editor, $action, $data ) use ( $centre_id ) {
        if ( ! is_array( $data ) )
            return 'Unknown action.';
        if ( ! isset( $data['action'] ) )
            return '';
        $action = $data['action'];
        if ( ! is_string( $action ) )
            return 'Unknown action.';
        // create sets lf_center itself; remove is cancelled by preRemove (a field is deleted by an edit)
        if ( $action === 'create' || $action === 'remove' )
            return '';
        if ( $action !== 'edit' )
            return 'Unknown action.';
        if ( empty( $data['data'] ) || ! is_array( $data['data'] ) )
            return 'Nothing to save.';
        foreach ( array_keys( $data['data'] ) as $key ) {
            $row = $editor->db()->select( 'dh_letter_fields', 'lf_center',
                array( 'lf_id' => str_replace( $editor->idPrefix(), '', $key ) ) )->fetch();
            if ( ! $row || (int) $row['lf_center'] !== (int) $centre_id )
                return 'This merge field does not belong to this centre.';
        }
        return '';
    } )
    ->where( 'lf_deleted', 0)
    ->where( 'lf_center', $centre_id);
	return $editor;
}


function dh_get_letter($type, $id, $event, $letter_id = 0, $comment = '')
{
	if ( ! in_array($type, array('applicant', 'student', 'r-teacher', 'a-teacher', 'lc-admin')) )
	{
		return array('result' => false, 'msg' => 'Invalid Type');
	}
	$delivery_type = DELIVERY_TYPE_EMAIL;
	$q = "";
	switch( $type )
	{
		case 'applicant':
			$q = "select a.a_id, a.a_type, a.a_center, a.a_course, a.a_f_name, a.a_m_name, a.a_l_name, a.a_address, a.a_zip, a.a_phone_mobile, a.a_mob_country, a.a_email, a.a_gender, a.a_dob, a_conf_no, a.a_auth_code, a_login, a.a_center as 'CentreID', a_uri, a_lang_discourse, ci.c_name as 'a_city', co.c_name as 'a_country', s.s_name as 'a_state', ce.c_name as 'a_center', ce.c_phone, ce.c_fax, ce.c_email, ce.c_url, ce.c_address, ce.c_pincode,  cco.c_name 'c_country', cci.c_name as 'c_city', cs.s_name as 'c_state', cr.c_name as 'CourseName', cr.c_start, cr.c_end, cr.c_description, td.td_val1 as 'c_course_type_str', cr.c_course_type, ct_teacher, ce.c_sms, al.al_recommending, al.al_area_at, co.c_code as 'a_country_code'
				from dh_applicant a left join dh_country co on a.a_country=co.c_code left join dh_state s on (a.a_country=s.s_country and a.a_state=s.s_code) left join dh_city ci on a.a_city=ci.c_id  left join dh_center ce on a.a_center=ce.c_id left join dh_country cco on ce.c_country=cco.c_code left join dh_state cs on (ce.c_country=cs.s_country and ce.c_state=cs.s_code) left join dh_city cci on ce.c_city=cci.c_id left join dh_course cr on a.a_course=cr.c_id left join dh_type_detail td on cr.c_course_type=td.td_id left join dh_course_teacher on ct_course = cr.c_id left join dh_applicant_lc al on a.a_id=al.al_applicant where a.a_id='$id' ";
			break;
		case 'student':
			break;
		case 'r-teacher':
		case 'a-teacher':
		case 'lc-admin':
			$q = "select a.a_id, a.a_type, a.a_center, a.a_course, a.a_f_name, a.a_m_name, a.a_l_name, a.a_address, a.a_zip, a.a_phone_mobile, a.a_mob_country, a.a_email, a.a_gender, a.a_dob, a_conf_no, a.a_auth_code, a_login, a.a_center as 'CentreID', a_uri, a_lang_discourse, ci.c_name as 'a_city', co.c_name as 'a_country', s.s_name as 'a_state', ce.c_name as 'a_center', ce.c_phone, ce.c_fax, ce.c_email, ce.c_url, ce.c_address, ce.c_pincode,  cco.c_name 'c_country', cci.c_name as 'c_city', cs.s_name as 'c_state', cr.c_name as 'CourseName', cr.c_start, cr.c_end, cr.c_description, td.td_val1 as 'c_course_type_str', cr.c_course_type, ct_teacher, ce.c_sms, al.al_recommending, al.al_area_at, co.c_code as 'a_country_code'
				from dh_applicant a left join dh_country co on a.a_country=co.c_code left join dh_state s on (a.a_country=s.s_country and a.a_state=s.s_code) left join dh_city ci on a.a_city=ci.c_id  left join dh_center ce on a.a_center=ce.c_id left join dh_country cco on ce.c_country=cco.c_code left join dh_state cs on (ce.c_country=cs.s_country and ce.c_state=cs.s_code) left join dh_city cci on ce.c_city=cci.c_id left join dh_course cr on a.a_course=cr.c_id left join dh_type_detail td on cr.c_course_type=td.td_id left join dh_course_teacher on ct_course = cr.c_id left join dh_applicant_lc al on a.a_id=al.al_applicant where a.a_id='$id' ";			
			break;
	}
	$result = db_query($q);
	$row = $result->fetchAssoc();
	$centre = $row['CentreID'];


	if (($row['a_email'] == '') && ($row['a_phone_mobile'] == ''))
	{
		logit($centre, 'Letter', $id, 'No letter sent, No email or Mobile!' );		
		return array('result' => false, 'msg' => 'No Email or Mobile');
	}
	if (trim($row['a_email']) == '')
		$delivery_type = DELIVERY_TYPE_SMS;

	if ( $row['a_login'] == '' )
	{
		$row['a_login'] = $row['a_email'];
		if ( $delivery_type == DELIVERY_TYPE_SMS )
			$row['a_login'] = $row['a_phone_mobile'];
 		$row['a_auth_code'] = $id.generate_random_str(15);
		db_update('dh_applicant')->fields(array('a_auth_code' => $row['a_auth_code'], 'a_login' => $row['a_login']))->condition('a_id', $id)->execute();
	}
	$delivery_type = DELIVERY_TYPE_BOTH;	
	if (in_array($type, array('r-teacher', 'a-teacher', 'lc-admin')))
	{
		$teacher = '';
		if ($type == 'r-teacher') $teacher = $row['al_recommending'];
		if ($type == 'a-teacher') $teacher = $row['al_area_at'];
		if ($type == 'lc-admin') $teacher = $row['al_recommending'];
		if (in_array($type, array('r-teacher', 'a-teacher')))
			$q = "select t_email, t_mob_phone, t_country  from dh_teacher where CONCAT(t_f_name,' ', t_l_name) = '".addslashes($teacher)."' and t_status='Active' limit 1";
		else
			$q = "select c_lc_admin_email as 't_email' from dh_center where c_id=".$centre;
		$t_data = db_query($q)->fetchAssoc();
		$row['a_email'] = $t_data['t_email'];

		if (isset($t_data['t_country']))
		{
			if(in_array(strtoupper($t_data['t_country']), variable_get('at_countries_disabled', '')))
			{
				$row['eu_union'] = true;
			}
		}

		if (isset($row['a_country_code']))
		{
			if(in_array(strtoupper($row['a_country_code']), variable_get('at_countries_disabled', '')))
			{
				$row['eu_union'] = true;
			}
		}

		$q = "select al_id, al_area_auth, al_recommending_auth from dh_applicant_lc where al_applicant=".$id;
		$al_row = db_query($q)->fetchAssoc();
		$auth_area = $al_row['al_area_auth'];
		$auth_reco = $al_row['al_recommending_auth'];
		// Each step (recommending, area) has its own code, and a step without one gets a fresh code. A step's code is
		// wiped when that step's AT changes (trigger dh_lc_bu), so the new AT's email carries a new link and the
		// former AT's link stops working.
		$new_codes = array();
		if (!$auth_reco)
			$new_codes['al_recommending_auth'] = $auth_reco = dh_lc_review_code($id);
		if (!$auth_area)
			$new_codes['al_area_auth'] = $auth_area = dh_lc_review_code($id);
		if ($new_codes)
			db_update('dh_applicant_lc')->fields($new_codes)->condition('al_applicant', $id)->execute();
		// The codes go into a letter only through [ReviewLink], set below once the letter is known.
	}
	$search = _dh_letter_values($row, $id, $comment, isset($search) ? $search : array());

	// By status: the first fitting active letter (the automatic LC letters have their own status, LC Automatic, which
	// no application has: the long-course process sends them by id, found by name).
	$args = array(':c' => $row['CentreID']);
	if ( $letter_id == 0)
	{
		$where = " and l_event = :e and l_course_type in (:ct, '0') and l_deleted=0 order by l_course_type desc, l_name asc limit 1";
		$args += array(':e' => (string) $event, ':ct' => (string) $row['c_course_type']);
	}
	else
	{
		$where = " and l_id = :l";
		$args[':l'] = (int) $letter_id;
	}
	$q = "select l_id, l_name, l_subject, l_body, l_attachment, l_event, l_sms from dh_letter l where l_center = :c $where";
	//watchdog('LETTER', $q);
	$result = db_query($q, $args);
	$letter = $result->fetchAssoc();

	if ($letter['l_subject'] == '')
	{
		// The lookup with its values (centre, status, course type, letter id), as before the placeholders: no personal data.
		watchdog('LETTER', '@q -- @a', array('@q' => $q, '@a' => json_encode($args)));
		logit($centre, 'Letter', $id, 'No letter Found!' );		
		return array('result' => false, 'msg' => 'No Letter Found');
	}
	// A teacher's review link only in that teacher's own review letter (owner, 29 Nov 2026): [ReviewLink] is the link of
	// this LETTER's own step, and only when it goes to that step's teacher - the Recommending Review letter (R-ATReview)
	// to the Recommending AT, the Area letter (A-ATReview) to the Area AT. Every other letter gets no link (the field comes
	// out empty). The raw codes [RAuth] / [AAuth] are retired: never filled, in no letter (letter-check.inc refuses them).
	$own = ($letter['l_event'] == 'R-ATReview' && $type == 'r-teacher') ? 'r' : (($letter['l_event'] == 'A-ATReview' && $type == 'a-teacher') ? 'a' : '');
	$search['[ReviewLink]'] = $own === '' ? '' : dh_letter_review_link($own, $own == 'r' ? $auth_reco : $auth_area);
	$search['[RAuth]'] = $search['[AAuth]'] = '';
	// A review letter never goes to the other step's teacher.
	if (in_array($type, array('r-teacher', 'a-teacher')) && dh_letter_is_at_event($letter['l_event']) && $own === '')
	{
		logit($centre, 'Letter', $id, 'Letter not sent: this review letter is for the other review step');
		return array('result' => false, 'msg' => 'Review letter for the other step');
	}
	// Never email an AT a broken review link: no setting, no email.
	if (in_array($type, array('r-teacher', 'a-teacher')) && strpos($letter['l_subject'].$letter['l_body'].$letter['l_sms'], '[ReviewLink]') !== FALSE
		&& $search['[ReviewLink]'] === '')
	{
		logit($centre, 'Letter', $id, 'Letter not sent: the review link setting is empty (DIPI admin settings)');
		return array('result' => false, 'msg' => 'Review link setting is empty');
	}
	$letter_id = $letter['l_id'];
	$letter_name = $letter['l_name'];
	$event_name = $letter['l_event'];
	list($subject, $body, $sms_body) = _dh_letter_merge($letter, $search);
	$unfilled = _dh_letter_unfilled_all($subject, $body, $sms_body, $search, $centre);

	// The file on disk; '' (and its name in attachment_missing) when it cannot be found.
	$attachment = dh_letter_attachment_path($letter['l_attachment']);
	$attachment_missing = (trim((string) $letter['l_attachment']) !== '' && $attachment === '') ? drupal_basename($letter['l_attachment']) : '';

	if ($row['c_sms'])
		$delivery_type = DELIVERY_TYPE_BOTH;
	$out = array('result' => true, 'row' => $row, 'attachment' => $attachment, 'attachment_missing' => $attachment_missing,
		'subject' => $subject, 'body' => $body, 'sms_body' => $sms_body, 
		'delivery_type' => $delivery_type, 'letter_name' => $letter_name,
		'letter_id' => $letter_id, 'conf_no' => $row['a_conf_no'], 'unfilled' => $unfilled );
	return $out;
}

/**
 * The merge-field values for one person and course: DIPI's own fields from $row (the
 * applicant/course/centre row read by dh_get_letter), then the centre's letter fields,
 * which may themselves use DIPI's fields. $id is the applicant (0 for a preview: no AT
 * details). $search may already hold [RAuth]/[AAuth] for AT letters.
 */
/* Values for the teacher-change letters' fields ([PreviousRecommendingAT], [PreviousAreaTeacher], [ChooseTeacherLink]):
   set by dh_lc_teacher_letter() just before its send and cleared after. Called with no argument: the current values. */
function dh_letter_extra_values($set = NULL)
{
	static $values = array();
	if ($set !== NULL)
		$values = $set;
	return $values;
}

function _dh_letter_values($row, $id, $comment, $search = array())
{
	$age = 0;
	if ( $row['a_dob'] )
	{
		$age = date_diff(date_create($row['a_dob']), date_create('today'))->y;
	}
	$view_link = variable_get('applicant_url', ''); //'http://applicant.vipassana.co';

	$search['[FirstName]'] 		= $row['a_f_name'];
	$search['[MiddleName]'] 	= $row['a_m_name'];
	$search['[LastName]'] 		= $row['a_l_name'];
	$search['[RegisteredMobile]'] = dh_format_mobile(isset($row['a_mob_country']) ? $row['a_mob_country'] : '', $row['a_phone_mobile']);
	$search['[Applicantadd]'] 	= $row['a_address'];
	$search['[ApplicantCity]'] 	= $row['a_city'];
	$search['[ApplicantCountry]']= $row['a_country'];
	$search['[ApplicantState]'] = $row['a_state'];
	$search['[ApplicantPinCode]']= $row['a_zip'];
	$search['[ApplicantGender]']= $row['a_gender'];
	$search['[Age]'] 			= $age;
	$search['[ApplicantEmail]'] = $row['a_email'];
	$search['[AuthLogin]'] 		= $row['a_login'];
	$search['[AuthCode]'] 		= $row['a_auth_code'];
	$search['[ViewLink]'] 		= $view_link;
	$search['[CourseName]'] 	= $row['CourseName'];
	$search['[StartDate]'] 		= date("jS F Y", strtotime($row['c_start']));
	$search['[EndDate]'] 		= date("jS F Y", strtotime($row['c_end']));
  $search['[StartDateNum]']    = date("d-m-Y", strtotime($row['c_start']));
  $search['[EndDateNum]']    = date("d-m-Y", strtotime($row['c_end']));
	$search['[CourseType]'] 	= $row['c_course_type_str']; //trim(str_replace('Course', '', 
	$search['[CourseDescription]'] 	= trim($row['c_description']);
	$search['[CentreName]'] 	= $row['a_center'];
	$search['[CentreAdd]'] 		= $row['c_address'];
	$search['[CentreCity]'] 	= $row['c_city'];
	$search['[CentreState]'] 	= $row['c_state'];
	$search['[CentreCountry]'] 	= $row['c_country'];
	$search['[CentrePinCode]'] 	= $row['c_pincode'];
	$search['[CentrePhone]'] 	= $row['c_phone'];
	$search['[CentreFax]']	 	= $row['c_fax'];
	$search['[CentreEmail]'] 	= $row['c_email'];
	$search['[CentreUrl]'] 		= $row['c_url'];
	$search['[ApplicantID]'] 	= $row['a_id'];
  $search['[ApplicantLang]']  = $row['a_lang_discourse'];
	$search['[ConfirmationNo]'] = $row['a_conf_no'];
	$search['[ApplicantType]']  = $row['a_type'];
	$search['[RecommendingAT]'] = $row['al_recommending'];
	$search['[AreaTeacher]'] = $row['al_area_at'];
	// The teacher-change letters' fields (dh_lc_teacher_letter sets them just for that send; '' in every other letter).
	$extra = dh_letter_extra_values();
	$search['[PreviousRecommendingAT]'] = isset($extra['prev_reco']) ? $extra['prev_reco'] : '';
	$search['[PreviousAreaTeacher]'] = isset($extra['prev_area']) ? $extra['prev_area'] : '';
	$search['[ChooseTeacherLink]'] = isset($extra['choose_link']) ? $extra['choose_link'] : '';
	$search['[UserInput]'] 		= $comment;
	// Start empty: when no teacher of the applicant's gender is confirmed, the loop below adds
	// nothing, and [ATDetails] used to go out as written (prod: ~360 Attended letters in 6 months).
	$search['[ATDetails]'] = '';
	if ((strtotime(date('Y-m-d')) >= $row['c_end']) && $row['ct_teacher'] <> '')
	{
		$q = "select CONCAT(t_f_name,' ',t_l_name,' | ','Contact: ',t_mob_phone,' | ','Email: ',t_email) as 'teacher' from dh_teacher left join dh_course_teacher on ct_teacher = t_id left join dh_applicant on a_course = ct_course where a_id = '$id' and a_gender = t_gender  and ct_status='Confirmed' order by t_f_name asc ";
		$rows = db_query($q);
		foreach( $rows as $r )
			$search['[ATDetails]'] .= $r->teacher."\n";
	}
	else
	{
		$search['[ATDetails]']  = '';
	}

	$q = "select lf_name, lf_value from dh_letter_fields where lf_center=".$row['CentreID']." and lf_deleted=0";
	$merge_fields = db_query($q)->fetchAllKeyed();
	// DIPI's own values for the review-only fields always win: a centre field with the same name is ignored.
	$at_only = dh_letter_at_only_fields();
	foreach ($merge_fields as $key => $value) 
	{
		if (isset($at_only['['.$key.']']))
			continue;
		$search['['.$key.']'] = str_replace (array_keys($search), array_values($search), $value);
	}
	return $search;
}

/**
 * Fill the merge fields of a letter. The body and SMS are filled twice so a centre
 * field whose value uses another centre field is filled too.
 * @return array(subject, body, sms)
 */
function _dh_letter_merge($letter, $search)
{
	$subject = str_replace(array_keys($search), array_values($search), $letter['l_subject']);
	$body = str_replace(array_keys($search), array_values($search), $letter['l_body']);
	$body = str_replace(array_keys($search), array_values($search), $body);

	$sms_body = str_replace(array_keys($search), array_values($search), $letter['l_sms']);
	$sms_body = str_replace(array_keys($search), array_values($search), $sms_body);
	return array($subject, $body, $sms_body);
}

/** Fields left unfilled after merging (see dh_letter_unfilled), across subject, body and SMS. */
function _dh_letter_unfilled_all($subject, $body, $sms_body, $search, $centre)
{
	// only DIPI's own values count as "filled-in data"; brackets in a centre field's text are still checked
	$values = array();
	foreach (array_merge(_dh_letter_builtin_fields(), array('[RAuth]', '[AAuth]', '[ReviewLink]')) as $k)
		if (isset($search[$k]))
			$values[] = $search[$k];
	$values = implode("\n", $values);
	$known = dh_letter_known_fields($centre);
	return array_values(array_unique(array_merge(
		dh_letter_unfilled($subject, $values, FALSE, $known),
		dh_letter_unfilled($body, $values, TRUE, $known),
		dh_letter_unfilled($sms_body, $values, FALSE, $known))));
}

/**
 * Turn <img> tags that point to letter-uploaded images (public://letters/images)
 * into CID inline attachments, so the image is embedded in the email itself
 * instead of linked by URL. This keeps the internal DIPI URL out of applicant
 * emails and makes the image render without "show images".
 *
 * Externally-hosted images (http/https on other hosts), data: URIs, and letters
 * with no such images are returned unchanged. If a referenced file is missing on
 * disk, that tag is left exactly as-is -- it never breaks the body or the send.
 *
 * @param string $html Letter body HTML.
 * @return array ('html' => string, 'inline' => array of array('filePath','filename'))
 */
function _dh_letter_embed_inline_images($html)
{
	$inline = array();
	if ($html === '' || stripos($html, '<img') === FALSE)
		return array('html' => $html, 'inline' => $inline);

	$marker = '/' . trim(variable_get('file_public_path', 'sites/default/files'), '/') . '/letters/images/';
	$seen = array();

	$new = preg_replace_callback(
		'/(<img\b[^>]*?\bsrc\s*=\s*)(["\'])(.*?)\2/i',
		function ($m) use (&$inline, &$seen, $marker) {
			$path = parse_url(html_entity_decode($m[3]), PHP_URL_PATH);
			if (!$path || strpos($path, $marker) === FALSE)
				return $m[0]; // external / unrelated -> leave untouched

			$name = rawurldecode(basename($path));
			if ($name === '' || strpos($name, '..') !== FALSE)
				return $m[0];

			$real = drupal_realpath('public://letters/images/' . $name);
			if (!$real || !is_file($real))
				return $m[0]; // file gone -> don't break the tag

			if (!isset($seen[$name])) {
				$inline[] = array('filePath' => $real, 'filename' => $name);
				$seen[$name] = TRUE;
			}
			return $m[1] . $m[2] . 'cid:' . $name . $m[2];
		},
		$html
	);

	// preg_replace_callback() returns NULL on failure (e.g. backtrack limit on a
	// very large body); fall back to the original body with no inline images so a
	// send is never broken by this step.
	if ($new === NULL)
		return array('html' => $html, 'inline' => array());

	return array('html' => $new, 'inline' => $inline);
}

/**
 * The file on disk for a stored letter attachment, or '' when it is not there or is empty (a failed upload). Uploads are stored as
 * private:///letters/… but Drupal writes private://letters/… when it renames a clashing upload (_0, _1 …);
 * drupal_realpath() reads both. (A plain text swap of 'private://' lost the '/' for the second form.)
 */
function dh_letter_attachment_path($uri)
{
	$uri = trim((string) $uri);
	if ($uri === '')
		return '';
	$path = (strpos($uri, '://') !== FALSE) ? drupal_realpath($uri) : $uri;
	return dh_letter_file_usable($path) ? $path : '';
}

/** A file that can be attached: there, readable and not empty (Mailgun would send an empty one as it is). */
function dh_letter_file_usable($path)
{
	return $path && is_file($path) && is_readable($path) && filesize($path) > 0;
}

/**
 * Mailgun attachment options for these files. A file that is not there (or is empty) is left out and its name added to
 * $missing: Mailgun would otherwise send it as an empty attachment.
 */
function dh_letter_mail_attachments(array $paths, array &$missing)
{
	$out = array();
	foreach ($paths as $p)
	{
		if (dh_letter_file_usable($p))
			$out[] = array('filePath' => $p, 'filename' => drupal_basename($p));
		else
			$missing[] = $p ? drupal_basename($p) : 'application PDF';
	}
	return $out;
}

function dh_send_letter($type, $id, $event, $letter_id = 0, $comment = '', $force_delivery_type = 0, $footer = '')
{
  $ret_val = array();
	global $user;

	$orig_letter_id = $letter_id;
	$ret = dh_get_letter($type, $id, $event, $letter_id, $comment);

	if (!$ret['result'])
	{
		$ret_val['error'] = $ret['msg'];
		return $ret_val;
	}

	$row = $ret['row'];
	$centre = $row['CentreID'];
	$course = $row['a_course'];
	$letter_id = $ret['letter_id'];
	$subject = $ret['subject'];
	$body = $ret['body']."<br>".$footer;
	$sms_body = $ret['sms_body'];
	$conf_no = $ret['conf_no'];
	$attachment = array();
	if ( $ret['attachment'] <> '')
		$attachment[] = $ret['attachment'];
	$attach_missing = (isset($ret['attachment_missing']) && $ret['attachment_missing'] !== '') ? array($ret['attachment_missing']) : array();
	if ($force_delivery_type)
		$delivery_type = $force_delivery_type;
	else
		$delivery_type = $ret['delivery_type'];
	$letter_name = $ret['letter_name'];
	$unfilled = isset($ret['unfilled']) ? $ret['unfilled'] : array();
	$delivery_type = DELIVERY_TYPE_BOTH;

	$STATUS_CONFIRMED = db_query("select td_val1 from dh_type_detail where td_type='COURSE-SYSTEM-STATUS' and td_key in ('STATUS-CONFIRMED', 'STATUS-EXPECTED')")->fetchCol();
	if (  in_array($event, $STATUS_CONFIRMED) )
	{
		if ( $row['a_uri'] == '' )
			$row['a_uri'] = create_application_pdf($row['a_id']);

		$ret = s3_get_file(variable_get('s3_bucket_name', ''), str_replace("private:///", '', $row['a_uri']), 'file', 'pdf');
		$attachment[] = $ret['data'];
	}
	if ( in_array($event, array('R-ATReview', 'A-ATReview')) )
	{
		if ( $row['a_uri'] == '' )
			$row['a_uri'] = create_application_pdf($row['a_id']);

		if (!isset($row['eu_union']))
		{
			$ret = s3_get_file(variable_get('s3_bucket_name', ''), str_replace("private:///", '', $row['a_uri']), 'file', 'pdf');
			//$attachment[] = str_replace("private://", drupal_realpath("private://"), $row['a_uri']);
			$attachment[] = $ret['data'];
		}
	
		if ($row['a_email'] == '')
		{
			$log = "No email found for AT ";
			logit($centre,  'Letter', $id, $log );
            $ret_val['error'] = "No email found for AT";
            if ( in_array($event, array('R-ATReview')) )
            {
                $user_ids = db_query("select td_key, td_val1 from dh_type_detail where td_type='COURSE-APPLICANT'")->fetchAllKeyed();
                _update_status($id, "R-ATTransfer", $user_ids['COURSE-SYSTEM-UID']);
                $ret_val['error'] .= ", application moved to R-ATTransfer";
                // Tell the student, with the link to choose another teacher (inc/letter-protect.inc).
                dh_lc_teacher_letter($id, 'returned');
            }

			return $ret_val;
		}
	}

	// Tests only (tests/*.php set it in their own process): record the letter at the point it would go out, and send
	// nothing. Never set by the site.
	if (isset($GLOBALS['dh_letter_capture']) && is_array($GLOBALS['dh_letter_capture']))
	{
		$GLOBALS['dh_letter_capture'][] = array('type' => $type, 'app' => (int) $id, 'event' => $event, 'letter_id' => (int) $letter_id,
			'subject' => $subject, 'body' => $body, 'sms' => $sms_body);
		return array('captured' => TRUE);
	}
  $center_setting = db_query("select cs_email_from_name, cs_email_reply_to, cs_whatsapp_msg from dh_center_setting where cs_center=".$row['CentreID'])->fetchAssoc();

	if ( ($delivery_type == DELIVERY_TYPE_EMAIL) || ($delivery_type == DELIVERY_TYPE_BOTH) )
	{

		//$from = $center_setting['cs_email_from_name'];
		$from = $center_setting['cs_email_from_name'].' <'.$center_setting['cs_email_reply_to'].'>';
		$mg = Mailgun::create(variable_get('mailgun_key', ''));
		$test_mode = variable_get('mode_test', '0');
		$to = $row['a_email'];

		if ( $test_mode )
			$to = variable_get('mode_test_emails', '');

		// Embed letter-uploaded images as CID inline attachments so they travel
		// inside the email (no DIPI URL exposed; renders without "show images").
		// External images / letters with no uploaded images are unaffected.
		$embedded = _dh_letter_embed_inline_images($body);
		$body = $embedded['html'];

		$options = array(
		  'from'    => $from,
		  'to'      => $to,  //info@dhamma.net.in
		  'subject' => $subject,
		  'html'    => $body,
		  'v:app-id' => $id,
		  'v:test-mode' => $test_mode
		);

//		  'cc'      => 'vinay@vinay.in',

		// Only files that are really there; a missing one is sent without and logged below.
		$attach_opts = dh_letter_mail_attachments($attachment, $attach_missing);
		if ($attach_opts)
			$options['attachment'] = $attach_opts;

		// Inline (CID) images referenced as cid: in the body above.
		if ( !empty($embedded['inline']) )
			foreach ( $embedded['inline'] as $img )
				$options['inline'][] = $img;

    $mailgun_domain = get_mailgun_domain($from);

		$res = $mg->messages()->send($mailgun_domain, $options );

    $ret_val['email_res_id'] = $res->getId();

		//watchdog('MAILGUN', print_r($res, true));
		$log = "Letter sent (Email: $to) - ".$letter_name." ( Response: ".$res->getId()." )";
		if ($comment <> '')
			$log .= " ($comment)";
		// fields DIPI could not fill (a wrong or missing merge field in the letter) show in the activity
		if ($unfilled)
			$log .= " - unfilled: ".implode(' ', $unfilled);
		if ($attach_missing)
		{
			$log .= " - attachment missing, sent without it: ".implode(', ', $attach_missing);
			watchdog('LETTER', 'Attachment missing, letter @l sent without it at centre @c: @f',
				array('@l' => $letter_id, '@c' => $centre, '@f' => implode(', ', $attach_missing)), WATCHDOG_WARNING);
		}
		logit($centre,  'Letter', $id, $log );

		// Email accepted for this application -> clear any "Email Error" flag from
		// a previous delivery failure. A real later bounce re-flags it via the
		// webhook. Skipped for AT-directed letters (they email the AT, not the
		// applicant) and for test-mode sends.
		if ( !$test_mode && !in_array($event, array('R-ATReview', 'A-ATReview')) )
			dh_clear_email_error($id, $centre);

		if ($mg)
		{
			unset($mg);
			$mg = null;
		}

		if ($res)
		{
			unset($res);
			$res = null;
		}
	}
	
	if ( ($delivery_type == DELIVERY_TYPE_SMS) || ($delivery_type == DELIVERY_TYPE_BOTH) )
	{
		$sms_url = variable_get('sms_url', '');
		//$sms_url = str_replace(array('%phone', '%data'), array($row['a_phone_mobile'], urlencode($sms_body)), $sms_url );
		//$response = file_get_contents($sms_url);
		if ( (!in_array(strtolower($event), array('custom', 'expected', 'attended', 'errors', 'left', 'duplicate'))) && (in_array($type, array('applicant', 'student'))) && $center_setting['cs_whatsapp_msg'] )
		{
      $a_type = "Sit";
      if ($row['a_type'] == "Sevak")
        $a_type = "Serve";

			if ($conf_no <> '')
      {
        // $event .= " (".$conf_no.", ".$a_type.")";
        $event .= " (".$conf_no.")";
      }
      // else
      // {
      //   $event .= " (".$a_type.")";
      // }

			$params = array(implode(' ', array_filter(array(trim($row['a_f_name']), trim($row['a_m_name']), trim($row['a_l_name'])), 'strlen')), $row['CourseName'], $event);
			
			if ($row['a_phone_mobile'])
			{
				$wa_id = whatsapp_360_get_waid("+".$row['a_mob_country'].$row['a_phone_mobile']);
				if ($wa_id)
				{
					$response = send_whatsapp_360($wa_id, "status_update_2", $params );
                    if($response)
                    {
                        $log = "WhatsApp sent - ".$event." ( Response: $response )";
                        dh_sms_billing( $centre, $course, $letter_id, $id, $row['a_phone_mobile']);
                        logit($centre,  'Letter', $id, $log );
                    }
                    else
                    {
                        logit($centre,  'Letter', $id, "Could not send whatsapp" );
                    }

				}
				else
					logit($centre,  'Letter', $id, "Could not get contact whatsapp id to send" );
			}
			else
				logit($centre,  'Letter', $id, "Mobile number not present, not sending whatsapp" );
			
		}
	}
	// An Attended letter to an applicant: store the date, so finalize never sends it again (inc/student-sync.inc).
	dh_attended_mail_note($type, $id, $event);
  return $ret_val;
}

function dh_sms_billing( $centre, $course, $letter, $applicant, $mobile )
{
	$sms = array();
	$sms['cs_center'] = $centre;
	$sms['cs_course'] = $course;
	$sms['cs_letter'] = $letter;
	$sms['cs_applicant'] = $applicant;
	$sms['cs_mobile'] = $mobile;
	/*$credits = floor($size/160);
	if (($size % 160) > 0)
		$credits += 1;
	*/
	$sms['cs_credits_used'] = 1;
	db_insert('dh_center_sms')->fields($sms)->execute();
}


/** DIPI's own merge fields (filled by _dh_letter_values). */
function _dh_letter_builtin_fields()
{
	return array('[FirstName]', '[MiddleName]', '[LastName]', '[RegisteredMobile]', '[Applicantadd]', '[ApplicantCity]', '[ApplicantCountry]', 
		'[ApplicantState]', '[ApplicantPinCode]', '[ApplicantGender]', '[Age]', '[ApplicantEmail]', '[AuthLogin]', '[AuthCode]', '[ViewLink]', '[CourseName]',
		'[StartDate]', '[EndDate]', '[StartDateNum]', '[EndDateNum]', '[CourseType]', '[CourseDescription]', '[CentreName]', '[CentreAdd]', '[CentreCity]', '[CentreState]', '[CentreCountry]',
		'[CentrePinCode]', '[CentrePhone]', '[CentreFax]', '[CentreEmail]', '[CentreUrl]', '[ApplicantID]', '[ApplicantLang]', '[ConfirmationNo]', '[UserInput]',
		'[RecommendingAT]', '[AreaTeacher]', '[ApplicantType]', '[ATDetails]',
		'[PreviousRecommendingAT]', '[PreviousAreaTeacher]', '[ChooseTeacherLink]');
}

function _get_letter_fields( $centre )
{
	$FIELDS = _dh_letter_builtin_fields();

	$q = "select lf_name from dh_letter_fields where lf_center = $centre  and lf_deleted =0  order by lf_name"; //(0, $centre)
	$custom_fields = db_query($q)->fetchCol();
	foreach ($custom_fields as $key => $value) 
		$FIELDS[] = '['.$value.']';
//	drupal_set_message(print_r($custom_fields, true));
//	if (! empty($custom_fields))
//		$FIELDS += $custom_fields;
	return $FIELDS;
}


/**
 * System uid used as the actor for automated email-status changes (webhook +
 * successful-send clears).
 */
function _dh_email_system_uid()
{
	return db_query("select td_val1 from dh_type_detail where td_type='COURSE-APPLICANT' and td_key='COURSE-SYSTEM-UID'")->fetchField();
}

/**
 * Flag an application with the auto-managed "Email Error" system tag and record
 * the failure reason in the application activity log. Used when Mailgun reports
 * a delivery failure (bounced/dropped/failed/rejected/complained).
 */
function dh_mark_email_error($app_id, $centre_id, $reason = '')
{
	_dh_tag_mark_system($app_id, $centre_id, DH_EMAIL_ERROR_TAG, DH_EMAIL_ERROR_TAG_COLOR, _dh_email_system_uid());
	if ($reason !== '')
		logit($centre_id, 'Letter', $app_id, $reason);
}

/**
 * Clear the "Email Error" tag once email works again for this application (a
 * Mailgun 'delivered' event, or a subsequent successful send). Idempotent: a
 * no-op if the application is not currently flagged.
 */
function dh_clear_email_error($app_id, $centre_id)
{
	_dh_tag_unmark_system($app_id, $centre_id, DH_EMAIL_ERROR_TAG, _dh_email_system_uid());
}

/**
 * Apply one Mailgun delivery event to the referenced application (or AT
 * application). Single point of truth shared by both webhook formats.
 *  - failure   -> add "Email Error" tag + log the reason.
 *  - delivered -> clear the tag.
 * Both are guarded so we only act when the event is about the application's
 * CURRENT email address. Test-mode events and events with no id are ignored.
 */
function _dh_mailgun_apply_event($app_id, $at_app_id, $event, $recipient, $test_mode, $desc)
{
	// The numbers come from the report: plain numbers only.
	$app_id = is_scalar($app_id) ? (int) $app_id : 0;
	$at_app_id = is_scalar($at_app_id) ? (int) $at_app_id : 0;
	if ($test_mode == 1)
		return;

	$is_failure = in_array($event, array('bounced', 'dropped', 'failed', 'rejected', 'complained'));
	$is_delivered = ($event == 'delivered');
	if (!$is_failure && !$is_delivered)
		return;

	if ($app_id)
	{
		$row = db_query("select a_center, a_email from dh_applicant where a_id=:id", array(':id' => $app_id))->fetchAssoc();
		if (!$row)
			return;
		// Only (un)flag when the event concerns the application's current address;
		// a stale bounce for a since-corrected email must not touch it.
		if ($recipient !== '' && $row['a_email'] !== $recipient)
			return;
		if ($is_failure)
			dh_mark_email_error($app_id, $row['a_center'], $desc);
		else
			dh_clear_email_error($app_id, $row['a_center']);
	}
	elseif ($at_app_id && $is_failure)
	{
		// AT applications are not taggable; keep the existing course-teacher log.
		log_course_teacher($at_app_id, $desc);
	}
}

/**
 * The key Mailgun signs its delivery reports with: the "Mailgun Webhook Signing Key" box on Mail Settings
 * when it holds a value, else the sending key (mailgun_key) - this account's reports are signed with the
 * sending key. An EMPTY box counts as not set: saving Mail Settings stores the empty box, and it must never
 * become an empty key (anyone can sign with an empty key). '' = no key at all.
 */
function dh_mailgun_webhook_key()
{
	$key = (string) variable_get('mailgun_webhook_signing_key', '');
	if ($key === '')
		$key = (string) variable_get('mailgun_key', '');
	return $key;
}

/** TRUE only for a report really signed by Mailgun. With no key at all nothing is trusted. */
function dh_mailgun_signature_ok($timestamp, $token, $signature)
{
	$key = dh_mailgun_webhook_key();
	if ($key === '' || !is_scalar($timestamp) || !is_scalar($token) || !is_string($signature) || $signature === '')
		return FALSE;
	return hash_equals(hash_hmac('sha256', $timestamp . $token, $key), $signature);
}

/**
 * Mailgun webhook - legacy flat ($_POST) format. Parses and delegates to the
 * shared handler. Kept working in case Mailgun still posts the old format.
 */
function mailgun_webhook()
{
	$post_data = $_POST;
	if ($_SERVER['REQUEST_METHOD'] == 'POST'
		&& isset($post_data['timestamp'], $post_data['token'], $post_data['signature'])
		&& dh_mailgun_signature_ok($post_data['timestamp'], $post_data['token'], $post_data['signature']))
	{
		$event = isset($post_data['event']) ? $post_data['event'] : '';
		$recipient = isset($post_data['recipient']) ? $post_data['recipient'] : '';
		$test_mode = isset($post_data['test-mode']) ? $post_data['test-mode'] : 0;
		$desc = strtoupper($event) . " - " . $recipient;
		if (isset($post_data['error'])) $desc .= " " . $post_data['error'];
		if (isset($post_data['reason'])) $desc .= " " . $post_data['reason'];
		if (isset($post_data['notification'])) $desc .= " (" . $post_data['notification'] . ") ";
		if (isset($post_data['description'])) $desc .= " " . $post_data['description'];
		_dh_mailgun_apply_event(
			isset($post_data['app-id']) ? $post_data['app-id'] : 0,
			isset($post_data['at-app-id']) ? $post_data['at-app-id'] : 0,
			$event, $recipient, $test_mode, $desc
		);
	}
	header('X-PHP-Response-Code: 200', true, 200);
	print "ok 200";
}

/**
 * Mailgun webhook - current nested-JSON format (event-data + signature). This
 * is the primary handler; point the Mailgun dashboard at /webhook3/mailgun.
 * Signature is verified with the dedicated webhook signing key (falling back to
 * the API key for backward-compatibility).
 */
function mailgun_webhook3()
{
	$post_data = json_decode(file_get_contents('php://input'), true);
	if (!_dh_mailgun_webhook3_handle($post_data))
		watchdog('WEBHOOK3', 'Invalid signature or payload: ' . substr(print_r($post_data, true), 0, 2000));
	header('X-PHP-Response-Code: 200', true, 200);
	print "ok 200";
}

/**
 * One delivery report in the current format (decoded JSON: signature + event-data). Acts only when Mailgun
 * really signed it. Returns FALSE for a report that is not signed right or has no event (logged by the caller).
 */
function _dh_mailgun_webhook3_handle($post_data)
{
	if (!is_array($post_data))
		return FALSE;
	$sig = (isset($post_data['signature']) && is_array($post_data['signature'])) ? $post_data['signature'] : array();
	$valid = isset($sig['timestamp'], $sig['token'], $sig['signature'])
		&& dh_mailgun_signature_ok($sig['timestamp'], $sig['token'], $sig['signature']);
	if (!$valid || !isset($post_data['event-data']) || !is_array($post_data['event-data']))
		return FALSE;

	$ed = $post_data['event-data'];
	$uv = (isset($ed['user-variables']) && is_array($ed['user-variables'])) ? $ed['user-variables'] : array();
	$event = isset($ed['event']) ? $ed['event'] : '';
	$recipient = isset($ed['recipient']) ? $ed['recipient'] : '';
	$test_mode = isset($uv['test-mode']) ? $uv['test-mode'] : 0;

	$desc = '(3) ' . strtoupper($event) . " - " . $recipient;
	if (isset($ed['delivery-status']['code'])) $desc .= " " . $ed['delivery-status']['code'];
	if (isset($ed['reason'])) $desc .= " " . $ed['reason'];
	if (isset($ed['delivery-status']['message'])) $desc .= " (" . $ed['delivery-status']['message'] . ") ";
	if (isset($ed['delivery-status']['description'])) $desc .= " " . $ed['delivery-status']['description'];

	_dh_mailgun_apply_event(
		isset($uv['app-id']) ? $uv['app-id'] : 0,
		isset($uv['at-app-id']) ? $uv['at-app-id'] : 0,
		$event, $recipient, $test_mode, $desc
	);
	return TRUE;
}


function get_mailgun_domain($from)
{
    $mailgun_dhamma_domain = "";
    $mailgun_vridhamma_domain = "";
    $mailgun_domains = array_map('trim', explode(',', variable_get('mailgun_primary_domain', '')));

    $mailgun_domain = $mailgun_domains[0];
    $from_top_domain = implode('.', array_slice(explode('.', imap_rfc822_parse_adrlist($from, "")[0]->host), -2, 2));

    foreach($mailgun_domains as $d)
    {
        $mailgun_top_domain = implode('.', array_slice(explode('.', $d), -2, 2));
        if(strtolower($from_top_domain) == strtolower($mailgun_top_domain))
          $mailgun_domain = $d;
    }

    return $mailgun_domain;
}


/**
 * Transfer email (owner, 24 Nov 2026): after an application has moved to another course (same or another centre)
 * - by the registrar's Transfer, or by the TRANSFER keyword (WhatsApp / SMS / partner API) - the applicant gets a
 * short automatic email from DIPI Automation, with no reply address. Not sent when the course did not change or
 * there is no email address; in test mode only to the test address. Noted in the application's activity. A
 * failure is logged and never stops the move. Returns TRUE when sent (or captured by a test).
 */
/** A course as the transfer email names it: course names normally start with the centre ("Dhamma Giri / 10 Day /
 * 2026 / ..."), so the name alone; otherwise "<course> at <centre>". */
function dh_transfer_course_label($course, $centre)
{
	$course = trim((string) $course);
	$centre = trim((string) $centre);
	return ($centre === '' || stripos($course, $centre) === 0) ? $course : "$course at $centre";
}

function dh_send_transfer_email($app_id, $old_course, $new_course)
{
	$app_id = (int) $app_id;
	$old_course = (int) $old_course;
	$new_course = (int) $new_course;
	try
	{
		if (!$app_id || !$old_course || !$new_course || $old_course == $new_course)
			return FALSE;
		$a = db_query("select a_f_name, a_m_name, a_l_name, a_email, a_center from dh_applicant where a_id = :a", array(':a' => $app_id))->fetchAssoc();
		if (!$a || trim((string) $a['a_email']) === '')
			return FALSE;
		$course = function ($id) {
			return db_query("select co.c_name as course, ce.c_name as centre, ce.c_email, ce.c_phone from dh_course co
				left join dh_center ce on ce.c_id = co.c_center where co.c_id = :c", array(':c' => $id))->fetchAssoc();
		};
		$was = $course($old_course);
		$now = $course($new_course);
		if (!$was || !$now)
			return FALSE;

		$name = implode(' ', array_filter(array(trim((string) $a['a_f_name']), trim((string) $a['a_m_name']), trim((string) $a['a_l_name'])), 'strlen'));
		$contact = implode(', ', array_filter(array(trim((string) $now['c_email']), trim((string) $now['c_phone'])), 'strlen'));
		$from = 'DIPI Automation <noreply@vridhamma.org>';
		$subject = 'Your Vipassana course application has been transferred';
		$text = "Dear $name,\n\n"
			. "Your application for " . dh_transfer_course_label($was['course'], $was['centre']) . " has been transferred to "
			. dh_transfer_course_label($now['course'], $now['centre']) . ".\n\n"
			. "The new centre will review your application and contact you.\n\n"
			. ($contact !== '' ? "For questions, please contact {$now['centre']}: $contact.\n\n" : '')
			. "This is an automatic message. Please do not reply to this email.\n\n"
			. "- DIPI Automation\n";
		$test_mode = variable_get('mode_test', '0');
		$to = $test_mode ? (string) variable_get('mode_test_emails', '') : trim((string) $a['a_email']);

		// Tests only: record the email, send nothing.
		if (isset($GLOBALS['dh_letter_capture']) && is_array($GLOBALS['dh_letter_capture']))
			$GLOBALS['dh_letter_capture'][] = array('type' => 'transfer', 'app' => $app_id, 'from' => $from, 'to' => $to, 'subject' => $subject, 'text' => $text);
		else
		{
			if ($to === '')
				return FALSE;
			$mg = Mailgun::create(variable_get('mailgun_key', ''));
			$mg->messages()->send(get_mailgun_domain($from), array('from' => $from, 'to' => $to, 'subject' => $subject, 'text' => $text,
				'v:app-id' => $app_id, 'v:test-mode' => $test_mode));
		}
		logit($a['a_center'], 'Letter', $app_id, "Transfer email sent: {$was['course']} ({$was['centre']}) -> {$now['course']} ({$now['centre']})");
		return TRUE;
	}
	catch (Throwable $e)
	{
		watchdog('LETTER', 'Transfer email for application @a not sent: @m', array('@a' => $app_id, '@m' => $e->getMessage()), WATCHDOG_WARNING);
		return FALSE;
	}
}
