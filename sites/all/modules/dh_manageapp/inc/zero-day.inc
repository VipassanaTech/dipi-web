<?php

/**
 * A seat's printed label from its zero-based column and row.
 *
 * cs_seat_naming_conv:
 *   0  numerical - handled by the callers, not here
 *   1  alphabetical, columns lettered:  column A,B,C  row 1,2,3  -> "A1"
 *   2  alphabetical, columns numbered:  column 1,2,3  row A,B,C  -> "1A"
 *
 * One place, so the two conventions cannot drift between the four screens that
 * print seat numbers.
 */
function dh_seat_label($col, $row, $conv, $start = 0)
{
	/* $start: the grid's later start (inc/seat-label-start.inc); 0 = the normal start. It moves the columns only. */
	$start = (int) $start;
	if ($conv == 2)
		return dh_seat_letter($row) . ($col + 1 + $start);   /* row letter, column number: A1, A2 across a row */
	return dh_seat_letter($col + $start) . ($row + 1);       /* column letter, row number: A1, B1 across a row */
}

/**
 * A zero-based index as spreadsheet-style letters: 0->A .. 25->Z, 26->AA, ...
 *
 * A plain chr($n+65) breaks past Z, which matters here because convention 2 puts
 * the letters on the row axis and halls run to hundreds of rows (the data has
 * rows past 400). Convention 1 keeps letters on the columns, which never exceed
 * about twenty, so its output is unchanged.
 */
function dh_seat_letter($n)
{
	$n = (int) $n;
	$s = '';
	do {
		$s = chr(65 + ($n % 26)) . $s;
		$n = intdiv($n, 26) - 1;
	} while ($n >= 0);
	return $s;
}

/**
 * "Add" from an earlier application (app/add/<centre>/<course>?ref=<application>): the earlier application's number
 * when it is a plain number of an application this user may open (app_id_load: own centres or all-centre access,
 * and gender access), else 0 - so the form never shows another centre's applicant.
 */
function dh_add_ref_application($ref)
{
	if (!is_scalar($ref) || !ctype_digit((string) $ref))
		return 0;
	return app_id_load((string) $ref) ? (int) $ref : 0;
}

function dh_manage_day_zero()
{
	switch( arg(0) )
	{
		case 'zero-day':
			if ( arg(1) == '' )
				return drupal_get_form('dh_zero_select_centre');

			if ( arg(2) == '' )
				return drupal_get_form('dh_zero_select_course');

			return dh_zero_main();
		break;
		case 'teacher-list':
      $seating = 0;
      if (isset($_REQUEST['seating']) && ($_REQUEST['seating'] == 1))
        $seating = 1;
			zeroize_new_course_data(arg(1), arg(2));
			dh_generate_teacher_list(arg(1), arg(2), $seating);
		break;
		case 'manager-list':			
			zeroize_new_course_data(arg(1), arg(2));
			dh_generate_manager_list(arg(1), arg(2));
		break;
		case 'seating':
			zeroize_new_course_data(arg(1), arg(2));
			$other_course = db_query("select c_combined_seat_course from dh_course where c_id=".arg(2))->fetchField();
			if ($other_course > 0 )
				$course = array(arg(2), $other_course);
			else
				$course = arg(2);
			// Regenerate (?r=1): the whole plan or one section (?sec=), then the
			// plain address, so a browser refresh cannot regenerate again.
			if (isset($_REQUEST['r']))
			{
				list($to, $to_opts) = dh_seat_regen_run(arg(1), arg(2), $course, 'main', $_GET);
				drupal_goto($to, $to_opts);
			}
			return dh_generate_seating_plan(arg(1), $course);
		break;
		case 'group-seating':
			zeroize_new_course_data(arg(1), arg(2));
			$other_course = db_query("select c_combined_seat_course from dh_course where c_id=".arg(2))->fetchField();
			if ($other_course > 0 )
				$course = array(arg(2), $other_course);
			else
				$course = arg(2);
			// Regenerate (?r=1): the whole plan or one section (?sec=), then the
			// plain address, so a browser refresh cannot regenerate again.
			if (isset($_REQUEST['r']))
			{
				list($to, $to_opts) = dh_seat_regen_run(arg(1), arg(2), $course, 'group', $_GET);
				drupal_goto($to, $to_opts);
			}
			// Fill in positions for any unseated students, then render. Uses group
			// columns; the main hall plan is untouched.
			dh_auto_allocate_group_seats(arg(1), $course, FALSE);
			return dh_generate_group_seating_plan(arg(1), $course);
		break;
		case 'group-seating-update':
			$other_course = db_query("select c_combined_seat_course from dh_course where c_id=".arg(2))->fetchField();
			if ($other_course > 0 )
				$course = array(arg(2), $other_course);
			else
				$course = arg(2);
			dh_update_group_seating(arg(1), $course);
		break;
		case 'seating2':
			zeroize_new_course_data(arg(1), arg(2));
			return dh_generate_seating_plan2(arg(1), arg(2));
		break;
    case 'seating-update':
      $other_course = db_query("select c_combined_seat_course from dh_course where c_id=".arg(2))->fetchField();
      if ($other_course > 0 )
        $course = array(arg(2), $other_course);
      else
        $course = arg(2);
      dh_update_seating(arg(1), $course);
    break;
		case 'day0-list':
			return dh_zero_day_list(arg(1), arg(2));
		break;		
		case 'cell-list':
			zeroize_new_course_data(arg(1), arg(2));
			if (isset($_REQUEST['r']))
				generate_cell_list(arg(1), arg(2));
			$debug = 0 ;
			if (isset($_REQUEST['d']) && ($_REQUEST['d'] == 1))
				$debug = 1;
			return dh_cell_list(arg(1), arg(2), $debug, '', 'main');
		break;
		case 'group-cell-list':
			zeroize_new_course_data(arg(1), arg(2));
			if (isset($_REQUEST['r']))
				generate_group_cell_list(arg(1), arg(2));
			$debug = (isset($_REQUEST['d']) && $_REQUEST['d'] == 1) ? 1 : 0;
			return dh_cell_list(arg(1), arg(2), $debug, '', 'group');
		break;
		case 'dining-list':
			zeroize_new_course_data(arg(1), arg(2));
			if (isset($_REQUEST['r']))
				generate_dining_list(arg(1), arg(2));
			return dh_dining_list(arg(1), arg(2), 'default');
		break;
		case 'group-dining-list':
			zeroize_new_course_data(arg(1), arg(2));
			if (isset($_REQUEST['r']))
				generate_group_dining_list(arg(1), arg(2));
			return dh_dining_list(arg(1), arg(2), 'group');
		break;
		case 'laundry-list':
			return dh_laundry_list(arg(1), arg(2));
		break;		
		case 'valuable-list':
			return dh_valuable_list(arg(1), arg(2));
		break;		
		case 'student-chit':
      $seating = 0;
      if (isset($_REQUEST['seating']) && ($_REQUEST['seating'] == 1))
        $seating = 1;
			return dh_student_chit(arg(1), arg(2), $seating);
		break;
    case 'checking-slip':
      $seating = 0;
      if (isset($_REQUEST['seating']) && ($_REQUEST['seating'] == 1))
        $seating = 1;
      return dh_checking_slip(arg(1), arg(2), $seating);
    break;
		case 'app':
			$row = array();
			$ajax = '';
			if (arg(2) == 'edit') 
			{
				$ajax = arg(3);
				$row = db_query("select * from dh_applicant left join dh_applicant_extra on a_id=ae_applicant 
					left join dh_applicant_course on a_id=ac_applicant left join dh_applicant_attended on a_id=aa_applicant
					left join dh_applicant_lc on a_id=al_applicant 
					where a_id='".arg(1)."'")->fetchAssoc();
			}
			elseif ( arg(1) == 'add' ) 
			{
				$ajax = arg(4);
				// "Add" from an earlier application (?ref=): only a plain number of an application this user may open.
				$ref = dh_add_ref_application(isset($_REQUEST['ref']) ? $_REQUEST['ref'] : '');
				if ($ref)
				{
					$row = db_query("select * from dh_applicant left join dh_applicant_extra on a_id=ae_applicant 
						left join dh_applicant_course on a_id=ac_applicant left join dh_applicant_lc on a_id=al_applicant 
						where a_id = :a", array(':a' => $ref))->fetchAssoc();
					$row['ref'] = 1;
					$row['ref_id'] = $ref;
				}
				elseif (isset($_REQUEST['ref']) && $_REQUEST['ref'] !== '')
					drupal_set_message(t("That earlier application can't be used here, so the form starts empty."), 'warning');
			}

			if ($ajax <> '')
			{
				ctools_include('ajax');
    			ctools_include('modal');
   			  	drupal_add_library('system', 'ui.autocomplete');  			  	
   			  	ctools_add_js('manageapp', 'dh_manageapp', '');

    			$form_state = array(
      				'ajax' => TRUE,
      				'title' => t('Applicant Details'),
    			);
    			$form_state['build_info']['args'] = array($row);
    			$output = ctools_modal_form_wrapper('dh_ma_applicant_form', $form_state );
    			//$output[] = ctools_command_invoke(NULL, 'check_attending');
    			if (!empty($form_state['ajax_commands'])) 
    			{
     				 $output = $form_state['ajax_commands'];
    			}
    			//$output[] = ctools_ajax_command_reload();
    			print ajax_render($output);
    			drupal_exit();					
			}
			else				
				return drupal_get_form('dh_ma_applicant_form', $row);
				
		break;

	}
}


function dh_zero_select_centre($form, &$form_state)
{
	global $user;
	drupal_add_css(drupal_get_path('module', 'dh_manageapp').'/css/select2.min.css');
	drupal_add_js(drupal_get_path('module', 'dh_manageapp').'/js/select2.min.js');

	if ( user_access("access all centres"))
	{
		$admin = '<h1>SiteAdmin</h1><ul><li><h2>'.l("Add Centre", "centre/add").'</h2></li>'.
		'<li><h2>'.l("Manage User Mapping", "user-mapping").'</h2></li>'.
		'<li><h2>'.l("Search", "search-app").'</h2></li>';
		if (user_access('admin mass mail')) {
			$admin .= '<li><h2>'.l("Admin Bulk Email", "admin-bulk-mail").'</h2></li>';
		}
		$admin .= '</ul>';

		$form['a'] = array('#markup' => $admin );
		$q = "select c_id, c_name from dh_center order by c_name";
	}
	else if (user_access('access center dashboard')) 
	{
        drupal_goto('center-dashboard');
    } 
    else if (user_access('access all center dashboard')) {
        drupal_goto('vri-management');
    }
    else if (user_access('a-at review')) {
    	$search_lc = '<ul><li><h2>'.l("R-AT Review", "search-lc/r-atreview").'</h2></li>'.'<li><h2>'.l("A-AT Review", "search-lc/a-atreview").'</h2></li></ul>';
    	$form['a'] = array('#markup' => $search_lc );
    	$q = "select c_id, c_name from dh_center left join dh_user_center on (c_id=uc_center and uc_deleted=0) where uc_user='".$user->uid."' order by c_name";
    }
    else if (user_access('r-at review')) {
    	$search_lc = '<ul><li><h2>'.l("R-AT Review", "search-lc/r-atreview").'</h2></li></ul>';
    	$form['a'] = array('#markup' => $search_lc );
    	$q = "select c_id, c_name from dh_center left join dh_user_center on (c_id=uc_center and uc_deleted=0) where uc_user='".$user->uid."' order by c_name";
    }
	else
	{
		$res = db_query("select uc_center from dh_user_center where uc_user='".$user->uid."'  and uc_deleted=0");
		$c = 0;
		while($r = $res->fetchAssoc())
		{
			$centre = $r['uc_center'];
			$c++;
		}
		if (( $c == 1 ) && (is_numeric($centre)) )
			drupal_goto(arg(0)."/$centre");
		else
		{
			$q = "select c_id, c_name from dh_center left join dh_user_center on (c_id=uc_center and uc_deleted=0) where uc_user='".$user->uid."' order by c_name";
		}
	}
	$centres = db_query($q)->fetchAllKeyed();
	if ( count( $centres ) == 1 )
	{
		list($cid, $cname) = each($centres);
		drupal_goto(arg(0)."/".$cid);
	}
	$centres[''] = 'Choose';
	$form['centre'] = array('#title' => 'Select Centre', '#type' => 'select', '#options' => $centres, '#weight' => 1);
	$js = '
		(function ($) {
			$(document).ready(function(){
				$("#edit-centre").select2();
				$("#edit-centre").change(function(){
					//alert($(this).val());
					location.href = "/centre/"+$(this).val();
				});
			});
		})(jQuery);
	';
	drupal_add_js($js, 'inline');

	return $form;

}

function dh_zero_select_course($form, &$form_state, $with_header = true)
{
	global $user;
	$centre_name = db_query("select c_name from dh_center where c_id=".arg(1))->fetchField();
	$max_old_courses =  date('Y-m-d',strtotime("-".variable_get('max_old_courses', '6 month')));
	//$course_id = db_query("select c_id from dh_course where c_center='".arg(1)."' and c_start ='".date("Y-m-d")."' limit 1")->fetchField();
	$course_id = '';

	if ( $course_id == '' )
	{
		drupal_add_css(drupal_get_path('module', 'dh_manageapp').'/css/select2.min.css');
		drupal_add_js(drupal_get_path('module', 'dh_manageapp').'/js/select2.min.js');
		$title = '';
		if ( $with_header )
		{
			$title = '<h1>'.$centre_name.'</h1>';
			$form['a'] = array('#markup' => '<h2>'.l("Back to Dashboard", "centre/".arg(1)).'</h2>');
		}
		$q = "select c_id, c_name from dh_course where c_center='".arg(1)."' and c_start >='$max_old_courses' and c_deleted=0  order by c_start";
		$courses = array();
		$courses[''] = 'Choose';
		$courses += db_query($q)->fetchAllKeyed();
		$form['course'] = array('#title' => 'Select Course', '#type' => 'select', '#options' => $courses, '#weight' => 1,
			'#prefix' => $title);
		// "Go to any course" — searches this centre's FULL history (select2 + AJAX),
		// for courses older than the 6-month window above.
		$form['course_any'] = array('#title' => 'Go to any course', '#type' => 'select',
			'#options' => array('' => ''), '#weight' => 2,
			'#description' => 'Type course name, type, date or course id.');
	}
	else
		drupal_goto("zero-day/".arg(1)."/$course_id");

	$js = '
		(function ($) {
			$(document).ready(function(){
				$("#edit-course").select2();
				$("#edit-course").change(function(){
					//alert($(this).val());
					location.href = "/course/'.arg(1).'/"+$(this).val();
				});
				$("#edit-course-any").select2({
					placeholder: "Type course name, type, date or course id...",
					minimumInputLength: 2,
					ajax: {
						url: "/course-search/'.arg(1).'",
						dataType: "json",
						delay: 250,
						data: function (params) { return { term: params.term }; },
						processResults: function (data) { return { results: data.results }; },
						cache: true
					}
				});
				$("#edit-course-any").change(function(){
					var v = $(this).val();
					if (v) location.href = "/course/'.arg(1).'/"+v;
				});
			});
		})(jQuery);
	';
	drupal_add_js($js, 'inline');
	return $form;
}

/**
 * JSON course search behind the dashboard "Go to any course" box (select2 AJAX).
 * Scope: one centre's FULL course history. The typed text is split into words and
 * EVERY word must match the course on at least one dimension (AND across words):
 * course name, course-type label (td_val1), course id, the start-date YEAR, or the
 * start-date MONTH name/abbrev. So "2025 August" = courses starting Aug 2025;
 * "2025 August 1 day" / "2025 1 day" add the type. Display is the course NAME only.
 * Returns select2-shaped results, newest first, capped.
 *
 * NB: the request param is 'term', NOT 'q' — in Drupal 7 ?q= is the reserved
 * clean-URL path param and would hijack routing (404 the request).
 */
function dh_course_search($centre_id)
{
	$centre_id = (int) $centre_id;
	$raw = isset($_GET['term']) ? trim($_GET['term']) : '';
	$tokens = preg_split('/\s+/', $raw, -1, PREG_SPLIT_NO_EMPTY);

	$where = array("c.c_center = :centre", "c.c_deleted = 0");
	$args = array(':centre' => $centre_id);
	foreach ($tokens as $i => $tok)
	{
		$c = ':c' . $i;   // contains-match  (%tok%)
		$p = ':p' . $i;   // prefix-match    (tok%)  — for month names (aug -> August)
		$args[$c] = '%' . db_like($tok) . '%';
		$args[$p] = db_like($tok) . '%';
		$where[] = "(c_name like $c"
		         . " or td_val1 like $c"
		         . " or cast(c_id as char) like $c"
		         . " or date_format(c_start, '%Y') like $c"
		         . " or monthname(c_start) like $p"
		         . " or date_format(c_start, '%b') like $p)";
	}
	$sql = "select c_id, c_name
	        from dh_course c
	        left join dh_type_detail td on c.c_course_type = td.td_id
	        where " . implode(' and ', $where) . "
	        order by c_start desc limit 20";
	$res = db_query($sql, $args);
	$out = array();
	foreach ($res as $r)
	{
		$out[] = array('id' => (int) $r->c_id, 'text' => trim((string) $r->c_name));
	}
	drupal_json_output(array('results' => $out));
	drupal_exit();
}


/**
 * Course types whose students do not stay overnight (1 Day Course, Children Course): Zero Day does not
 * insist on a room for them, though staff may still give one. Keys of dh_type_detail.
 */
function dh_room_optional_types()
{
	return array('1-DayOSC', 'Child-Teen');
}

/** TRUE when Zero Day may save an arrival without a room for this course. */
function dh_room_optional($course_id)
{
	$key = db_query("select td.td_key from dh_course c join dh_type_detail td on td.td_id = c.c_course_type where c.c_id = :c",
		array(':c' => (int) $course_id))->fetchField();
	return in_array((string) $key, dh_room_optional_types(), TRUE);
}

function dh_get_acco($centre_id, $course_id)
{
	// The new room list (rooms.inc) once the centre has rooms; the old typed list before that.
	if (dh_rooms_centre_has_rooms($centre_id))
		return dh_rooms_acco($centre_id);
	$acco['M'] = $acco['F'] = array();
	$q = "select csa_gender, csa_section, csa_room from dh_center_setting_acco where csa_center=:c and csa_deleted=0";
	$result = db_query($q, array(':c' => (int) $centre_id));
	while($r = $result->fetchAssoc())
	{
		$temp = explode(",", $r['csa_room']);
		foreach($temp as $v )
			if (trim($v) <> '')
				$acco[strtoupper($r['csa_gender'])][$r['csa_section']][] = trim($v); 
	}
	return $acco;
}

function dh_get_alloted($centre_id, $course_id)
{
	$alloted['M'] = $alloted['F'] = array();
	// A place in a shared (male + female) section is taken for both sides, whoever holds it.
	$shared = dh_rooms_shared_sections($centre_id);
	$q = "select a_gender, aa_section, aa_acco from dh_applicant left join dh_applicant_attended on a_id=aa_applicant where a_course=$course_id and a_attended=1";
	$result = db_query($q);
	while($r = $result->fetchAssoc())
	{
		// Saved places may start with a space; the room list is trimmed, so trim here too.
		$sec = trim((string) $r['aa_section']);
		$plc = trim((string) $r['aa_acco']);
		if ($plc === '')
			continue;
		foreach (dh_rooms_is_shared($shared, $sec) ? array('M', 'F') : array(strtoupper($r['a_gender'])) as $g)
			$alloted[$g][$sec][] = $plc;
	}
	return $alloted;
}


function dh_manageapp_list($centre_id, $course_id)
{
	$q = "select a_id, a_uri, a_conf_no as 'ConfNo', concat(a_f_name, ' ',a_m_name, ' ',a_l_name) as 'Full Name', a_gender, c_name, a_city_str, TIMESTAMPDIFF( YEAR, a_dob, CURDATE() ) as 'Age' from dh_applicant left join dh_applicant_attended on a_id=aa_applicant left join dh_city on a_city=c_id where a_center='$centre_id' and a_course='$course_id' and a_attended=0 order by a_f_name, a_m_name, a_l_name";
//and a_status='Confirmed' 
	$result = db_query($q);
	$rows = array();
	while( $r = $result->fetchAssoc() )
	{
		unset($rs);

		$rs[] = $r['a_id'];
		$rs[] = $r['ConfNo'];
		$links = array();
		if ( $r['a_uri'] <> '' )
			$links[] = l("PDF", "show-application/".$r['a_id'], array('attributes' => array("target" => "_blank")));
		$links[] = l("View", "application-view/".$r['a_id'], array('attributes' => array("target" => "_blank")));
		$pdf_link = '&nbsp;('.implode(' | ', $links).')';
		$rs[] = l($r['Full Name'],'app/'.$r['a_id'].'/edit', array('attributes' => array('appid' => $r['a_id'] )) ).$pdf_link;
		$rs[] = (strtoupper($r['a_gender'])=='M')?'Male':'Female';
		$rs[] = $r['c_name']?$r['c_name']:$r['a_city_str']; 
		$rs[] = $r['Age'];
		$rows[] = array_values($rs);
	}
	$header = array('Action', 'ConfNo', 'Name', 'Gender', 'City', 'Age');
	$attributes = array('id' => 'table-applicants');
  $out = "<h2><br>Unattended Applicants</h2>";
	$out .= theme('table', array('header' => $header, 'rows' => $rows, 'attributes' => $attributes));
	return $out;
}

function dh_zero_main()
{
	ctools_include('modal');
	ctools_include('ajax');
  	ctools_modal_add_js();
	drupal_add_library('system', 'ui.core');
	drupal_add_library('system', 'ui.dialog');

  	$_SESSION['lasturi'] = $_SERVER['REQUEST_URI'];

	$finalized = db_query("select c_finalized from dh_course where c_id=".arg(2))->fetchField();
	if ( $finalized )
	{
		drupal_set_message("Course has been Finalized, cannot access zero day", "error");
		drupal_goto("course/".arg(1)."/".arg(2));
	}


  	$q = "select c_name from dh_course where c_id=".arg(2);
  	$course_name = db_query($q)->fetchField();
  	$out = '<h3>'.l("Back to Course", "course/".arg(1).'/'.arg(2)).'&nbsp;&nbsp;|&nbsp;&nbsp;'.l("Back to Dashboard", "centre/".arg(1)).'&nbsp;&nbsp;|&nbsp;&nbsp;'.l("Room Board", "room-board/".arg(1).'/'.arg(2)).'</h3>';
  	$out .= '<h2>'.$course_name.'</h2>';
  	$out .= '<h4>'._ma_make_link('Add New Applicant', 'app/add/'.arg(1).'/'.arg(2)).'</h4>';

	//drupal_add_js(drupal_get_path('module', 'dh_manageapp').'/datatables.min.js' );
	//drupal_add_css(drupal_get_path('module', 'dh_manageapp').'/datatables.min.css' );
	drupal_add_css( libraries_get_path("editor"). "/DataTables/datatables.min.css");
	drupal_add_css('
	  .validateTips {
	  	color: #ff0000;
	  	font-weight: bold;
	  }
		', 'inline');

	drupal_add_js( libraries_get_path("editor").  "/DataTables/datatables.min.js");

	$centre_id = arg(1);
	$course_id = arg(2);

	$acco_json = json_encode(dh_get_acco($centre_id, $course_id));
	$alloted_json = json_encode(dh_get_alloted($centre_id, $course_id));
	module_load_include('inc', 'dh_manageapp', 'inc/allocate');
	// Per-section option lists (range + keep-aside) for the popup select2 pickers.
	$zd_secopts = function($cfgfield) use ($centre_id) {
		$cfg = db_query("select ".$cfgfield." from dh_center_setting where cs_center=:c", array(':c'=>$centre_id))->fetchField();
		$ini = ($cfg !== '' && $cfg !== NULL) ? parse_ini_string($cfg, TRUE, INI_SCANNER_RAW) : array();
		if (!is_array($ini)) $ini = array();
		$out = array();
		foreach ($ini as $sec => $vals) {
			if (!is_array($vals)) continue;
			$all = array_merge(
				dh_alloc_expand(isset($vals['Cells']) ? $vals['Cells'] : ''),
				dh_alloc_expand(isset($vals['Old']) ? $vals['Old'] : ''),
				dh_alloc_expand(isset($vals['New']) ? $vals['New'] : ''),
				dh_alloc_expand(isset($vals['Reserved']) ? $vals['Reserved'] : '')
			);
			$seen = array(); $u = array();
			foreach ($all as $v) { if ($v !== '' && !isset($seen[$v])) { $seen[$v] = TRUE; $u[] = $v; } }
			if ($u) $out[$sec] = $u;
		}
		return $out;
	};
	$cellopts_json = json_encode($zd_secopts('cs_cells_config'));
	$diningopts_json = json_encode($zd_secopts('cs_dining_config'));
	drupal_add_css(drupal_get_path('module', 'dh_manageapp').'/css/select2.min.css');
	drupal_add_js(drupal_get_path('module', 'dh_manageapp').'/js/select2.min.js');


	$out .= '<div id="applicant-list">'.dh_manageapp_list( $centre_id, $course_id ).'</div>';
	//$out .= '<div id="replace-me"></div>';
	$js = '
		(function ($) {
			var acco = '.$acco_json.';
			var alloted = '.$alloted_json.';
			var room_optional = '.(dh_room_optional($course_id) ? 'true' : 'false').';
			var ZD_HALLS = '.json_encode(dh_halls_js_codes($course_id)).';   // group => hall code; [] when the centre has 0 or 1 hall
			var room_info = '.json_encode(dh_rooms_place_index($centre_id)).';
			var room_overlap = '.json_encode(dh_rooms_overlap_taken($course_id)).';
			var room_toilets = '.json_encode(dh_room_toilet_types()).';
			var room_shared = '.json_encode(array_values(dh_rooms_shared_sections($centre_id))).';
			var room_sec_label = '.json_encode(dh_rooms_section_labels($centre_id)).';
			var ov_ok = "";
			var CELL_OPTS = '.$cellopts_json.';
			var DINING_OPTS = '.$diningopts_json.';
			var cur_gender = "";
			var cur_is_server = false;
			var cur_app_id = "";
			var app_table, att_table, def_room;

			// --- popup cell/dining select2 pickers (same idea as the workbench) ---
			function zdSecKey(resource, plan, gender, group, isServer){
				var base=(gender==="M"?"MALE":"FEMALE")+(isServer?"_SERVER":"");
				var O=(resource==="cell")?CELL_OPTS:DINING_OPTS;
				if(plan==="group"){ var k=base+"_"+group; if(group>0 && O[k]!==undefined) return k; }
				if(O[base]!==undefined) return base;
				return isServer?null:base;
			}
			function zdUsed(resource, plan, sec){
				var used={};
				if(!att_table || !sec) return used;
				var idx=(resource==="cell")?(plan==="group"?6:0):(plan==="group"?4:3);
				att_table.rows().every(function(){
					var d=this.data();
					var g=(d[3]==="Male")?"M":"F";
					var grp=parseInt(d[14],10)||0;
					var isS=/sevak|server/i.test((d[4]||"")+"");
					if(zdSecKey(resource,plan,g,grp,isS)!==sec) return;
					var packed=((d[15]||"")+"").split("||");
					var v=(packed[idx]||"").trim();
					if(v) used[v]=1;
				});
				return used;
			}
			function zdInitPicker($sel, resource, plan, cur, gender, group, isServer){
				if($sel.hasClass("select2-hidden-accessible")) $sel.select2("destroy");
				var sec=zdSecKey(resource,plan,gender,group,isServer);
				var O=(resource==="cell")?CELL_OPTS:DINING_OPTS;
				var all=(sec && O[sec])?O[sec]:[];
				var used=zdUsed(resource,plan,sec);
				cur=(cur||"").toString().trim();
				var added={};
				$sel.empty();
				$sel.append(new Option("",""));
				if(cur){ $sel.append(new Option(cur,cur,true,true)); added[cur]=1; }
				for(var i=0;i<all.length;i++){ var v=String(all[i]); if(!used[v] && !added[v]){ $sel.append(new Option(v,v)); added[v]=1; } }
				$sel.select2({tags:true, width:"100%", allowClear:true, placeholder:"—", dropdownParent:$sel.closest(".ui-dialog")});
				if(cur) $sel.val(cur).trigger("change.select2");
			}

			function load_editor()
			{
				// DataTables errors if initialised on an empty/placeholder table (a
				// course with no pending applicants renders an empty list), and that
				// error would abort the rest of this setup - which is why the attended
				// list could lose its Update buttons. Only enhance a table that has real
				// data rows (the theme empty-row is a single colspan cell), and guard
				// each table independently so one empty table cannot stop the other.
				function dhHasData(sel){ var $t = $(sel); if (!$t.length || $.fn.dataTable.isDataTable($t)) return false; return $t.find("tbody > tr").filter(function(){ return $(this).children("td").length > 1; }).length > 0; }
				if (dhHasData("#table-applicants")) app_table = $("#table-applicants").DataTable({
				    "columnDefs": [{
				      "targets": 0,
				      "data": null,
				      "sortable": false,
				      "defaultContent": "<button>Update</button>"
				    }]

				});
				if (dhHasData("#table-attending")) att_table = $("#table-attending").DataTable({
				    "columnDefs": [{
				      "targets": 0,
				      "data": null,
				      "sortable": false,
				      "defaultContent": "<button>Update</button>"
				    }, 
				    {
				    	"targets": 15,
				    	"visible": false,
				    	"searchable": false,
				    },
				    {
				    	"targets": 14,
				    	"render": function (d, type) { return (type === "display" && ZD_HALLS[d]) ? d + " · " + ZD_HALLS[d] : d; }
				    }]
				});


			}

			function attended_dialog(params)
			{
				var name = $("<div/>").html(params.applicant_name).text().toUpperCase();
				var group = "";
				for(i=1; i<10; i++)
					group += "<option value=\""+i+"\">"+i+(ZD_HALLS[i] ? " · "+ZD_HALLS[i] : "")+"</option>";
				var s = $("<select/>").append(new Option("Choose", ""));
				$.each(params.sections, function(key, item) {
					var ovs = (room_overlap[cur_gender] && room_overlap[cur_gender][key]) || {};
					var n = get_rooms(key, cur_gender).filter(function (p) { return !ovs[p]; }).length;
					var lab = (room_sec_label[cur_gender] && room_sec_label[cur_gender][key]) || key;
					s.append(new Option(lab+" ("+n+" free"+(room_shared.indexOf(key) > -1 ? ", male + female" : "")+")", key));
				});
				s = s.html();
				var out = "" +
				"<div id=\"dialog-form\" title=\"Student Attended\">"+
				"  <div class=\"zd-head\"><span class=\"title-applicant-name\">"+name+"</span>"+
				"    <label class=\"zd-attend\">Attending <input type=\"checkbox\" name=\"attending\" id=\"attending\" value=\"1\" checked=checked></label>"+
				"  </div>"+
				"  <p class=\"validateTips\"></p>"+
				"  <form class=\"zd-form\">"+
				"    <div class=\"zd-row\">"+
				"      <div class=\"zd-group\"><div class=\"zd-group-title\">Room &amp; Group</div><div class=\"zd-fields\">"+
				"        <div class=\"zd-field\"><label for=\"section\">Section"+(room_optional ? " (optional)" : "")+"</label><select name=\"section\" id=\"section\" class=\"form-control attending-fields\">"+s+"</select></div>"+
				"        <div class=\"zd-field\"><label for=\"room-no\">Room No"+(room_optional ? " (optional)" : "")+"</label><select name=\"room-no\" id=\"room-no\" class=\"form-control attending-fields\"><option value=\"\">Choose</option></select></div>"+
				"        <div class=\"zd-field zd-sep\"><label for=\"group\">Group</label><select name=\"group\" id=\"group\" class=\"form-control attending-fields\">"+group+"</select></div>"+
				"      </div></div>"+
				"      <div class=\"zd-group\"><div class=\"zd-group-title\">Special Seating</div><div class=\"zd-fields zd-radios\">"+
				"        <label><input type=\"radio\" id=\"special-seating-none\" name=\"specialseat\" class=\"attending-fields\"> None</label>"+
				"        <label><input type=\"radio\" id=\"special-seating-chowky\" name=\"specialseat\" class=\"attending-fields\"> Chowky</label>"+
				"        <label><input type=\"radio\" id=\"special-seating-chair\" name=\"specialseat\" class=\"attending-fields\"> Chair</label>"+
				"        <label><input type=\"radio\" id=\"special-seating-backrest\" name=\"specialseat\" class=\"attending-fields\"> BackRest</label>"+
				"      </div></div>"+
				"    </div>"+
				"    <div class=\"zd-row\">"+
				"      <div class=\"zd-group\"><div class=\"zd-group-title\">Cell</div><div class=\"zd-fields\">"+
				"        <div class=\"zd-field\"><label for=\"cell\">Cell No</label><div class=\"zd-valrow\"><select name=\"cell\" id=\"cell\" class=\"form-control attending-fields\"></select><label class=\"zd-fix\"><input type=\"checkbox\" name=\"cellfixed\" id=\"cell-fixed\" value=\"1\" class=\"attending-fields\"> Fixed</label></div></div>"+
				"        <div class=\"zd-field\"><label for=\"groupcell\">Group Cell No</label><div class=\"zd-valrow\"><select name=\"groupcell\" id=\"groupcell\" class=\"form-control attending-fields\"></select><label class=\"zd-fix\"><input type=\"checkbox\" name=\"groupcellfixed\" id=\"groupcell-fixed\" value=\"1\" class=\"attending-fields\"> Fixed</label></div></div>"+
				"      </div></div>"+
				"      <div class=\"zd-group\"><div class=\"zd-group-title\">Dining</div><div class=\"zd-fields\">"+
				"        <div class=\"zd-field\"><label for=\"dining\">Dining No</label><div class=\"zd-valrow\"><select name=\"dining\" id=\"dining\" class=\"form-control attending-fields\"></select><label class=\"zd-fix\"><input type=\"checkbox\" name=\"diningfixed\" id=\"dining-fixed\" value=\"1\" class=\"attending-fields\"> Fixed</label></div></div>"+
				"        <div class=\"zd-field\"><label for=\"groupdining\">Group Dining No</label><div class=\"zd-valrow\"><select name=\"groupdining\" id=\"groupdining\" class=\"form-control attending-fields\"></select><label class=\"zd-fix\"><input type=\"checkbox\" name=\"groupdiningfixed\" id=\"groupdining-fixed\" value=\"1\" class=\"attending-fields\"> Fixed</label></div></div>"+
				"      </div></div>"+
				"      <div class=\"zd-group\"><div class=\"zd-group-title\">Lists</div><div class=\"zd-fields\">"+
				"        <div class=\"zd-field\"><label for=\"laundry\">Laundry</label><input type=\"text\" name=\"laundry\" id=\"laundry\" value=\"\" class=\"form-control attending-fields\"></div>"+
				"        <div class=\"zd-field\"><label for=\"valuable\">Valuable</label><input type=\"text\" name=\"valuable\" id=\"valuable\" value=\"\" class=\"form-control attending-fields\"></div>"+
				"      </div></div>"+
				"    </div>"+
				"    <div class=\"zd-group zd-comments\"><div class=\"zd-group-title\">Comments</div>"+
				"      <textarea name=\"comments\" id=\"comments\" rows=\"3\" class=\"form-control attending-fields\"></textarea>"+
				"    </div>"+
				"  </form>"+
				"</div>";

				return out;
			}			
			function check_attending()
			{
				//alert("called - "+$("input[name=attending]:checked").val());
		 		if( $("input[name=attending]:checked").val() )
					$(".attending-fields").prop("disabled", false);
				else
					$(".attending-fields").prop("disabled", true);				
			}

			function get_sections( gender )
			{
				var sec = {};
				$.each(acco[gender], function(key, item) 
				{
					if ( item.length > 0 )
						sec[key] = key;
				});	
				return sec;
			}

			function get_rooms( section, gender, default_room = "" )
			{
				var rooms = (acco[gender] && acco[gender][section]) ? acco[gender][section].slice() : [];
				if (alloted[gender][section])
				{
					$.each(alloted[gender][section], function(key, item) 
					{
						if ( item != default_room )
						{
							var i = rooms.indexOf(item);
							if (i > -1)
								rooms.splice(i, 1);
						}
					});						
				}
				return rooms;
			}

			$(document).ready(function(){
			    //form = dialog.find( "form" ).on( "submit", function( event ) {
			    //  event.preventDefault();
			    //});

				load_editor();
	  		  	$(document).on( "click", "#table-applicants tbody button,#table-attending tbody button", function () {
				    var row_id = $(this).parents("tr");
				    var t = $(this).closest("table");
				    var data;
				    if (t.attr("id") == "table-applicants")
				    	data = app_table.row(row_id).data();
				    else
				    	data = att_table.row(row_id).data();

				    //$(".title-applicant-name").html(data[2]);
				    cur_app_id =  $(data[2]).attr("appid");
					if ( data[3] == "Male")
						cur_gender = "M";
					else
						cur_gender = "F";
				    def_room = "";
				    ov_ok = "";

				    var sections = get_sections( cur_gender );
				    //console.log(sections);
				    var d = $("#dialog-div").html( attended_dialog({applicant_name: data[2], sections: sections })).dialog({
				      	height: "auto",
				      	width: Math.min(900, $(window).width() - 30),
				      	modal: true,
			      	dialogClass: "zd-dialog",
				      	buttons: {
				        	"Update": function() { 
					        	var $o = $("#room-no option:selected");
					        	if ($o.attr("data-overlap") && ov_ok !== $("#room-no").val()) {
					        		if (!confirm("This place is used by " + $o.attr("data-overlap") + " at the same time. Use it anyway?")) return;
					        		ov_ok = $("#room-no").val();
					        	}
					        	$(".ui-dialog-buttonset").loading({zIndex: 9999});
					        	var payload = {s: $("#section").val(), r: $("#room-no").val(), g: $("#group").val(),l: $("#laundry").val(), v: $("#valuable").val(),
						          	c: $("#cell").val(), gc: $("#groupcell").val(), cf: $("#cell-fixed").is(":checked") , gcf: $("#groupcell-fixed").is(":checked") ,
						          	dn: $("#dining").val(), gdn: $("#groupdining").val(), df: $("#dining-fixed").is(":checked") , gdf: $("#groupdining-fixed").is(":checked") , chow: $("#special-seating-chowky").is(":checked") ,
						          	chai: $("#special-seating-chair").is(":checked"), back:  $("#special-seating-backrest").is(":checked"),
						          	comment: $("#comments").val(), a: $("#attending").is(":checked"),
						          	ov: (ov_ok && ov_ok === $("#room-no").val()) ? "1" : ""  };
					        	var send = function () { $.ajax({
						          url: "/app-update-attended/" + cur_app_id ,
						          method: "POST",
						          data: payload,
						          dataType: "json",
						        })
								.done(function( data ){
						          	if ( data.overlap === true || data.mixed === true )
						          	{
						          		$(".ui-dialog-buttonset").loading("stop");
						          		if (confirm(data.mixed === true ? data.msg : "This place is used by another course at the same time. Use it anyway?"))
						          		{
						          			if (data.overlap === true) { ov_ok = $("#room-no").val(); payload.ov = "1"; }
						          			if (data.mixed === true) payload.mx = "1";
						          			$(".ui-dialog-buttonset").loading({zIndex: 9999});
						          			send();
						          		}
						          	}
						          	else if ( ! data.status )
						          	{
						          		$(".validateTips").html(data.msg);
							        	$(".ui-dialog-buttonset").loading("stop");
						          	}
						          	else
						          	{
						          		$("#applicant-list").html(data.applicant);
						          		$("#attended-list").html(data.attended);
						          		acco = data.acco;
						          		alloted = data.alloted;
						          		load_editor();
							        	$(".ui-dialog-buttonset").loading("stop");
							        	d.dialog("close");
						          	}
						        })
								.fail(function(jqXHR, textStatus){
						        	$(".ui-dialog-buttonset").loading("stop");
									alert("Failed!!" + textStatus)

								}); };
					        	send();
				        	},
				        	Cancel: function() {
				          		$(this).dialog( "close" );
				        	}
				      	},
				      	close: function() {
				        	//form[ 0 ].reset();
				        	//allFields.removeClass( "ui-state-error" );
				      	}
			    	});
				    $("#section").select2({width: "100%", dropdownAutoWidth: true, dropdownParent: $("#section").closest(".ui-dialog")});
				    $("#section").trigger("change");
				    if (t.attr("id") == "table-attending")
				    {
				    	var temp;
				    	var sec = "";
				    	Object.keys(acco[cur_gender] || {}).forEach(function (sn) { if (data[8].indexOf(sn + "-") === 0 && sn.length > sec.length) sec = sn; });
				    	if (sec !== "") def_room = $.trim(data[8].substring(sec.length + 1));
				    	$("#section").val(sec).trigger("change");
				    	$("#laundry").val(data[9]);
				    	$("#valuable").val(data[10]);
				    	$("#special-seating-none").prop("checked", true);
				    	if (data[11] == "Yes") $("#special-seating-chowky").prop("checked", true);
				    	if (data[12] == "Yes") $("#special-seating-chair").prop("checked", true);
				    	if (data[13] == "Yes") $("#special-seating-backrest").prop("checked", true);
				    	$("#group").val(data[14]);
				    	$("#room-no").val(def_room).trigger("change");
				    	temp = data[15].split("||");
				    	if (temp[1] == "1") $("#cell-fixed").prop("checked", true);
				    	if (temp[7] == "1") $("#groupcell-fixed").prop("checked", true);
				    	$("#comments").val(temp[2]);
				    	if (temp[5] == "1") $("#dining-fixed").prop("checked", true);
				    	if (temp[8] == "1") $("#groupdining-fixed").prop("checked", true);
				    }
				    cur_is_server = (t.attr("id")=="table-attending") ? /sevak|server/i.test((data[4]||"")+"") : false;
				    var cur_group = parseInt($("#group").val(),10)||0;
				    var packed = (t.attr("id")=="table-attending" && data[15]) ? (data[15]+"").split("||") : [];
				    zdInitPicker($("#cell"),"cell","main", packed[0]||"", cur_gender, cur_group, cur_is_server);
				    zdInitPicker($("#groupcell"),"cell","group", packed[6]||"", cur_gender, cur_group, cur_is_server);
				    zdInitPicker($("#dining"),"dining","main", packed[3]||"", cur_gender, cur_group, cur_is_server);
				    zdInitPicker($("#groupdining"),"dining","group", packed[4]||"", cur_gender, cur_group, cur_is_server);
				});

				$(document).on("change", "input[type=checkbox][name=attending]", function(){
					check_attending();
				});

				$(document).on("change", "#group", function(){
					var grp=parseInt($(this).val(),10)||0;
					zdInitPicker($("#groupcell"),"cell","group", $("#groupcell").val()||"", cur_gender, grp, cur_is_server);
					zdInitPicker($("#groupdining"),"dining","group", $("#groupdining").val()||"", cur_gender, grp, cur_is_server);
				});

				$(document).on("change", "#section", function(){
					var sec = $(this).val(), r = get_rooms(sec, cur_gender, def_room);
					var info = (room_info[cur_gender] && room_info[cur_gender][sec]) || {};
					var ov = (room_overlap[cur_gender] && room_overlap[cur_gender][sec]) || {};
					var $r = $("#room-no");
					if ($r.data("select2")) $r.select2("destroy");
					$r.empty().append(new Option("Choose", ""));
					r.forEach(function (p) {
						var i = info[p], txt = p + (i ? " \u00b7 Room " + i.room + " \u00b7 " + (room_toilets[i.toilet] || "") : "");
						if (ov[p] && p !== def_room) txt += " \u00b7 used by " + ov[p];
						var o = new Option(txt, p);
						if (ov[p] && p !== def_room) $(o).attr("data-overlap", ov[p]);
						$r.append(o);
					});
					ov_ok = "";
					$r.select2({width: "100%", dropdownAutoWidth: true, dropdownParent: $r.closest(".ui-dialog")});

				});
			 
			});

		})(jQuery);

	';
	drupal_add_js($js, 'inline');
	drupal_add_css(drupal_get_path('module', 'dh_manageapp').'/css/manageapp.css');
	drupal_add_css('#dialog-form .zd-head{display:flex;align-items:center;gap:14px;flex-wrap:wrap;font-size:16px;font-weight:600;margin-bottom:8px}#dialog-form .zd-attend{font-size:14px}#dialog-form .zd-row{display:flex;gap:10px;flex-wrap:wrap;margin-bottom:10px}#dialog-form .zd-row>.zd-group{flex:1 1 200px}#dialog-form .zd-group{border:1px solid #e3e3e3;border-radius:6px;padding:8px 10px;background:#fafafa}#dialog-form .zd-group-title{font-size:11px;font-weight:700;text-transform:uppercase;letter-spacing:.03em;color:#777;margin-bottom:6px}#dialog-form .zd-fields{display:flex;flex-wrap:wrap;gap:10px;align-items:flex-end}#dialog-form .zd-field{display:flex;flex-direction:column;gap:2px}#dialog-form .zd-field label{font-size:12px;font-weight:600;color:#444;margin:0}#dialog-form .zd-field input[type=text],#dialog-form .zd-field select{padding:5px 7px;border:1px solid #bbb;border-radius:4px;min-width:78px}#dialog-form .zd-field.zd-check{align-items:center}#dialog-form .zd-field.zd-check input{width:18px;height:18px;margin-top:4px}#dialog-form .zd-radios{gap:16px}#dialog-form .zd-radios label{font-weight:600;display:inline-flex;align-items:center;gap:5px;margin:0}#dialog-form .zd-comments{margin-top:10px}#dialog-form .zd-comments textarea{width:100%;box-sizing:border-box}#dialog-form .zd-field .select2-container{min-width:160px}#dialog-form .zd-valrow{display:flex;align-items:center;gap:8px}#dialog-form .zd-valrow .select2-container{flex:1 1 auto}#dialog-form .zd-fix{display:inline-flex;align-items:center;gap:3px;font-weight:400;font-size:12px;white-space:nowrap;margin:0}#dialog-form .zd-fix input{width:16px;height:16px;margin:0}#dialog-form .zd-field.zd-sep{margin-left:18px;padding-left:18px;border-left:1px solid #ddd}.zd-dialog .select2-dropdown{z-index:10001}#dialog-form .validateTips{color:#a00;margin:4px 0}.zd-dialog{max-width:96vw !important}.zd-dialog .ui-dialog-content{max-height:72vh;overflow:auto}@media(max-width:640px){#dialog-form .zd-row{flex-direction:column}}', array('type' => 'inline'));

	$out .= '<div id="dialog-div"></div><div id="attended-list">'.dh_manageapp_attended($centre_id, $course_id).'</div>';

	return $out;
}



function dh_manageapp_attended( $centre, $course_id )
{
	$q = "select count(a_id) as 'c', a_gender, a_old, a_type from dh_applicant where a_course='".$course_id."' and a_status in ('Confirmed', 'Expected') group by a_gender, a_old, a_type";
	$res = db_query($q);
	$conf = array();
	while($r = $res->fetchAssoc())
	{
		$conf[$r['a_old']?'old':'new'][$r['a_gender']][$r['a_type']] = $r['c'];
	}

	//$q = "select a_id, a_center, a_gender, a_old, a_conf_no as 'ConfNo', concat(a_f_name, ' ',a_m_name, ' ',a_l_name) as 'Full Name', TIMESTAMPDIFF( YEAR, a_dob, CURDATE() ) as 'Age', ac_10d, ac_stp, ac_spl, ac_20d, ac_30d, ac_45d, ac_60d, ac_tsc, ac_teacher, aa_group, aa_acco, aa_section, aa_laundry, aa_chowky, aa_valuable, aa_chowky, aa_chair, aa_backrest from dh_applicant left join dh_applicant_course on a_id=ac_applicant left join dh_applicant_attended on a_id=aa_applicant where a_course='$course_id' and aa_acco IS NOT NULL order by a_f_name, a_m_name, a_l_name";
	$q = "select a_id, a_type, a_center, a_gender, a_old, a_conf_no as 'ConfNo', concat(a_f_name, ' ',a_m_name, ' ',a_l_name) as 'Full Name', TIMESTAMPDIFF( YEAR, a_dob, CURDATE() ) as 'Age', a_uri, ac_teen, ac_10d, ac_stp, ac_spl, ac_20d, ac_30d, ac_45d, ac_60d, ac_tsc, ac_teacher, aa_group, aa_acco, aa_section, aa_laundry, aa_cell, aa_cell_fixed, aa_group_cell, aa_group_cell_fixed, aa_comment, aa_dining, aa_group_dining, aa_dining_fixed, aa_group_dining_fixed, aa_valuable, aa_chowky, aa_chair, aa_backrest from dh_applicant left join dh_applicant_course on a_id=ac_applicant left join dh_applicant_attended on a_id=aa_applicant where a_course='$course_id' and a_attended=1 order by a_f_name, a_m_name, a_l_name";
	$result = db_query($q);
	$rows = array();
	$totals['new']['F']['Student'] = $totals['new']['F']['Sevak'] = $totals['old']['F']['Student'] = $totals['old']['F']['Sevak'] = $totals['new']['M']['Student'] = $totals['new']['M']['Sevak'] = $totals['old']['M']['Student'] = $totals['old']['M']['Sevak'] = 0;
	$special['new']['F']['chowky'] = $special['old']['F']['chowky'] = $special['new']['M']['chowky'] = $special['old']['M']['chowky'] = 0;
	$special['new']['F']['chair'] = $special['old']['F']['chair'] = $special['new']['M']['chair'] = $special['old']['M']['chair'] = 0;
	$special['new']['F']['backrest'] = $special['old']['F']['backrest'] = $special['new']['M']['backrest'] = $special['old']['M']['backrest'] = 0;
	$group = array();
	//$group['new']['F'][1] = $group['old']['F'][1] = $group['new']['M'][1] = $group['old']['M'][1] = 0;
	//$centre = 0;
	while( $r = $result->fetchAssoc() )
	{
		unset($rs);
		//$centre = $r['a_center'];
		$rs[] = $r['a_id'];
		$rs[] = $r['ConfNo'];
		$links = array();
		if ( $r['a_uri'] <> '' )
			$links[] = l("PDF", "show-application/".$r['a_id'], array('attributes' => array("target" => "_blank")));
		$links[] = l("View", "application-view/".$r['a_id'], array('attributes' => array("target" => "_blank")));
		$pdf_link = '<br>('.implode(' | ', $links).')';
		$rs[] = l($r['Full Name'],'app/'.$r['a_id'].'/edit',array('attributes' => array('appid' => $r['a_id'] ))).$pdf_link;
		$rs[] = ($r['a_gender']=='M')?'Male':'Female';
		$rs[] = $r['a_type'];
		$rs[] = $r['Age'];
		$rs[] = $r['ac_teen']+$r['ac_10d']+$r['ac_stp'];
		$rs[] = $r['ac_spl']+$r['ac_20d']+$r['ac_30d']+$r['ac_45d']+$r['ac_60d']+$r['ac_tsc'];
		$rs[] = $r['aa_section'].'-'.$r['aa_acco'];
		$rs[] = $r['aa_laundry'];
		$rs[] = $r['aa_valuable'];
		$rs[] = $r['aa_chowky']?'Yes':'No';
		$rs[] = $r['aa_chair']?'Yes':'No';
		$rs[] = $r['aa_backrest']?'Yes':'No';
		$rs[] = $r['aa_group'];
		$rs[] = $r['aa_cell']."||".$r['aa_cell_fixed']."||".$r['aa_comment']."||".$r['aa_dining']."||".$r['aa_group_dining']."||".$r['aa_dining_fixed']."||".$r['aa_group_cell']."||".$r['aa_group_cell_fixed']."||".$r['aa_group_dining_fixed'];
		$rows[] = array_values($rs);

		$totals[$r['a_old']?'old':'new'][strtoupper($r['a_gender'])][$r['a_type']] += 1;
		$special[$r['a_old']?'old':'new'][strtoupper($r['a_gender'])]['chowky'] += $r['aa_chowky'];
		$special[$r['a_old']?'old':'new'][strtoupper($r['a_gender'])]['chair'] += $r['aa_chair'];
		$special[$r['a_old']?'old':'new'][strtoupper($r['a_gender'])]['backrest'] += $r['aa_backrest'];
		if ( !isset($group[$r['aa_group']][$r['a_old']?'old':'new'][strtoupper($r['a_gender'])][$r['a_type']] ) )
			$group[$r['aa_group']][$r['a_old']?'old':'new'][strtoupper($r['a_gender'])][$r['a_type']] = 0;
		$group[$r['aa_group']][$r['a_old']?'old':'new'][strtoupper($r['a_gender'])][$r['a_type']] += 1;
	}
	$header = array('Update', 'ConfNo', 'Name', 'Gender', 'Type', 'Age', 'Teen/10D/STP', 'LC', 'RoomNo', 'Laundry', 'Valuable', 'Chowky', 'Chair', 'BackRest', 'Group', 'H' );
	$attributes = array('id' => 'table-attending');

	$nt = array("attributes" => array("target" => "_blank"));   // printable pages open in a new tab
	$out = '<br /><br /><h3>Attending Applicants  ( '.l("Assign Teacher", "assign-teacher/".$centre."/".$course_id).' | '.l("Teacher List", "teacher-list/".$centre."/".$course_id, $nt).' | '.l("Manager List", "manager-list/".$centre."/".$course_id, $nt).' | '.l("Seating Plan", "seating/".$centre."/".$course_id, $nt).' ('.l("Re-Gen", "seating/".$centre."/".$course_id, array("query" => array("r" => 1), "attributes" => array("target" => "_blank", "onclick" => 'return confirm("Regenerate will re-pack ALL sections (Male and Female) and DESTROY the current saved seating plan. To redo only one section, open the plan and use that section\'s Regenerate this section link. Continue?");'))).')  | '.l("Group-wise Seating", "group-seating/".$centre."/".$course_id, $nt).'  ) </h3>';
	if (!isset($totals['new']['M']['Student'])) $totals['new']['M']['Student'] = 0;
  if (!isset($totals['new']['M']['Sevak'])) $totals['new']['M']['Sevak'] = 0;
  if (!isset($totals['new']['F']['Student'])) $totals['new']['F']['Student'] = 0;
  if (!isset($totals['new']['F']['Sevak'])) $totals['new']['F']['Sevak'] = 0;
	$all_total = $totals['new']['M']['Student']+$totals['new']['M']['Sevak']+$totals['old']['M']['Student']+$totals['old']['M']['Sevak']+$totals['new']['F']['Student']+$totals['new']['F']['Sevak']+$totals['old']['F']['Student']+$totals['old']['F']['Sevak'];
	$rows_totals[] = array(
    'Attended Male',
    $totals['old']['M']['Student'],
    $totals['new']['M']['Student'],
    '<b>'.($totals['new']['M']['Student']+$totals['old']['M']['Student']).'<b>',
    ($totals['new']['M']['Sevak']+$totals['old']['M']['Sevak']),
    // '<b>'.($totals['new']['M']['Student']+$totals['old']['M']['Student']+$totals['new']['M']['Sevak']+$totals['old']['M']['Sevak']).'<b>',
  );
	$rows_totals[] = array(
    'Attended Female',
    $totals['old']['F']['Student'],
    $totals['new']['F']['Student'],
    '<b>'.($totals['new']['F']['Student']+$totals['old']['F']['Student']).'<b>',
    ($totals['new']['F']['Sevak']+$totals['old']['F']['Sevak']),
    // '<b>'.($totals['new']['F']['Student']+$totals['old']['F']['Student']+$totals['new']['F']['Sevak']+$totals['old']['F']['Sevak']).'<b>',
  );
	$rows_totals[] = array(
    '<b>Total</b>',
    ($totals['old']['M']['Student']+$totals['old']['F']['Student']),
    ($totals['new']['M']['Student']+$totals['new']['F']['Student']),
    '<b>'.($totals['new']['M']['Student']+$totals['old']['M']['Student']+$totals['new']['F']['Student']+$totals['old']['F']['Student']).'<b>',
    ($totals['new']['M']['Sevak']+$totals['old']['M']['Sevak']+$totals['new']['F']['Sevak']+$totals['old']['F']['Sevak']),
    // "<b>$all_total</b>",
  );

	$header_totals = array('', 'Old', 'New', 'Total', 'Server');
	if (!isset($conf['new']['M']['Student'])) $conf['new']['M']['Student'] = 0;
  if (!isset($conf['new']['M']['Sevak'])) $conf['new']['M']['Sevak'] = 0;
	if (!isset($conf['new']['F']['Student'])) $conf['new']['F']['Student'] = 0;
  if (!isset($conf['new']['F']['Sevak'])) $conf['new']['F']['Sevak'] = 0;
	$all_conf_total = $conf['new']['M']['Student']+$conf['new']['M']['Sevak']+$conf['old']['M']['Student']+$conf['old']['M']['Sevak']+$conf['new']['F']['Student']+$conf['new']['F']['Sevak']+$conf['old']['F']['Student']+$conf['old']['F']['Sevak'];
	$rows_conf[] = array(
    'Confirmed Male',
    $conf['old']['M']['Student'],
    $conf['new']['M']['Student'],
    '<b>'.($conf['new']['M']['Student']+$conf['old']['M']['Student']).'<b>',
    ($conf['new']['M']['Sevak']+$conf['old']['M']['Sevak']),
    // '<b>'.($conf['new']['M']['Student']+$conf['old']['M']['Student']+$conf['new']['M']['Sevak']+$conf['old']['M']['Sevak']).'<b>',
  );
	$rows_conf[] = array(
    'Confirmed Female',
    $conf['old']['F']['Student'],
    $conf['new']['F']['Student'],
    '<b>'.($conf['new']['F']['Student']+$conf['old']['F']['Student']).'<b>',
    ($conf['new']['F']['Sevak']+$conf['old']['F']['Sevak']),
    // '<b>'.($conf['new']['F']['Student']+$conf['old']['F']['Student']+$conf['new']['F']['Sevak']+$conf['old']['F']['Sevak']).'<b>',
  );
	$rows_conf[] = array(
    '<b>Total</b>',
    ($conf['old']['M']['Student']+$conf['old']['F']['Student']),
    ($conf['new']['M']['Student']+$conf['new']['F']['Student']),
    '<b>'.($conf['new']['M']['Student']+$conf['old']['M']['Student']+$conf['new']['F']['Student']+$conf['old']['F']['Student']).'<b>',
    ($conf['new']['M']['Sevak']+$conf['old']['M']['Sevak']+$conf['new']['F']['Sevak']+$conf['old']['F']['Sevak']),
    // "<b>$all_conf_total</b>",
  );


	$header_special = array('', 'Chowky', 'Chair', 'Backrest');
	$rows_special[] = array( 'Male', $special['old']['M']['chowky'].' (O) + '.$special['new']['M']['chowky'].' (N)',
								$special['old']['M']['chair'].' (O) + '.$special['new']['M']['chair'].' (N)', 
								$special['old']['M']['backrest'].' (O) + '.$special['new']['M']['backrest'].' (N)' );
	$rows_special[] = array( 'Female', $special['old']['F']['chowky'].' (O) + '.$special['new']['F']['chowky'].' (N)',
								$special['old']['F']['chair'].' (O) + '.$special['new']['F']['chair'].' (N)', 
								$special['old']['F']['backrest'].' (O) + '.$special['new']['F']['backrest'].' (N)' );
	$t_chowky = $special['old']['M']['chowky'] + $special['new']['M']['chowky'] + $special['old']['F']['chowky'] + $special['new']['F']['chowky'];
	$t_chair = $special['old']['M']['chair'] + $special['new']['M']['chair'] + $special['old']['F']['chair'] + $special['new']['F']['chair'];
	$t_backrest = $special['old']['M']['backrest'] + $special['new']['M']['backrest'] + $special['old']['F']['backrest'] + $special['new']['F']['backrest'];
	$rows_special[] = array( '<b>Total</b>', '<b>'.$t_chowky.'<b>', '<b>'.$t_chair.'</b>', "<b>$t_backrest</b>" );

    $group_teachers = db_query(
        "select ct_group,
        GROUP_CONCAT(concat(t_f_name, ' ', t_l_name) SEPARATOR ' | ')
        FROM `dh_course_teacher`
        left join dh_teacher on t_id=ct_teacher
        where ct_course=$course_id
        and ct_status='confirmed'
        group by ct_group"
    )->fetchAllKeyed();
	ksort($group);
	$header_group = array('Group No', 'Teachers', 'NM', 'OM', 'Total', 'SM', '&nbsp;&nbsp;', 'NF', 'OF', 'Total', 'SF');
	$rows_group = array(); $row = array();
	foreach( $group as $g_no => $v )
	{
		if ( ! isset($group[$g_no]['old']['M']['Student']) ) $group[$g_no]['old']['M']['Student'] = 0;
		if ( ! isset($group[$g_no]['new']['M']['Student']) ) $group[$g_no]['new']['M']['Student'] = 0;
		if ( ! isset($group[$g_no]['old']['F']['Student']) ) $group[$g_no]['old']['F']['Student'] = 0;
		if ( ! isset($group[$g_no]['new']['F']['Student']) ) $group[$g_no]['new']['F']['Student'] = 0;

        if ( ! isset($group[$g_no]['old']['M']['Sevak']) ) $group[$g_no]['old']['M']['Sevak'] = 0;
        if ( ! isset($group[$g_no]['new']['M']['Sevak']) ) $group[$g_no]['new']['M']['Sevak'] = 0;
        if ( ! isset($group[$g_no]['old']['F']['Sevak']) ) $group[$g_no]['old']['F']['Sevak'] = 0;
        if ( ! isset($group[$g_no]['new']['F']['Sevak']) ) $group[$g_no]['new']['F']['Sevak'] = 0;

		unset($row);
		$row[] = '<b>'.$g_no.check_plain(dh_halls_tail($course_id, $g_no, 'code')).'</b>';
        $row[] = '<b>'.$group_teachers[$g_no].'</b>';
		$row[] = $group[$g_no]['new']['M']['Student'];
		$row[] = $group[$g_no]['old']['M']['Student'];
		$row[] = '<b>'.($group[$g_no]['old']['M']['Student'] + $group[$g_no]['new']['M']['Student']).'</b>';
        $row[] = '<b>'.($group[$g_no]['old']['M']['Sevak'] + $group[$g_no]['new']['M']['Sevak']).'</b>';
		$row[] = '&nbsp;&nbsp;';
		$row[] = $group[$g_no]['new']['F']['Student'];
		$row[] = $group[$g_no]['old']['F']['Student'];
		$row[] = '<b>'.($group[$g_no]['old']['F']['Student'] + $group[$g_no]['new']['F']['Student']).'</b>';
        $row[] = '<b>'.($group[$g_no]['old']['F']['Sevak'] + $group[$g_no]['new']['F']['Sevak']).'</b>';
		$rows_group[] = $row;
	}


	$out .= '<div id="day-summary">';
	$out .= theme('table', array('header' => $header_totals, 'rows' => $rows_conf, 'attributes' => array('id' => 'table-conf') ));
	$out .= theme('table', array('header' => $header_totals, 'rows' => $rows_totals, 'attributes' => array('id' => 'table-totals') ));
	$out .= theme('table', array('header' => $header_special, 'rows' => $rows_special, 'attributes' => array('id' => 'table-special') ));
	if ( count($group) > 1 )
	{
		$out .= theme('table', array('header' => $header_group, 'rows' => $rows_group, 'attributes' => array('id' => 'table-group') ));
	}
	$out .= '</div><br />';
	if (count($rows) == 0 )
    $attributes = array('id' => 'table-attending-empty');
  $out .= "<br><h2>Attended Applicants</h2>";
	$out .= theme('table', array('header' => $header, 'rows' => $rows, 'attributes' => $attributes));
	return $out;
}


/**
 * Optional side (gender) scope for the read-only lists: teacher list and seating plan.
 * NULL (the default) = both genders, which is what the centre's own pages use.
 * The AT course view (dh_atportal/view-courses.inc) sets the teacher's side before it
 * calls a list, so the other side is left out of the query and of the output.
 */
function dh_view_gender_scope($set = NULL)
{
	$scope = &drupal_static(__FUNCTION__);
	if ($set !== NULL)
		$scope = array_values(array_intersect(array('M', 'F'), (array) $set));
	return $scope;
}

/* " and a_gender in (...)" for the current side scope; '' when no scope is set; an empty scope shows nobody. */
function dh_view_gender_sql($col = 'a_gender')
{
	$scope = dh_view_gender_scope();
	if ($scope === NULL)
		return '';
	return $scope ? " and $col in ('".implode("','", $scope)."')" : ' and 1=0';
}

/* TRUE if gender M or F is shown under the current side scope. */
function dh_view_gender_on($g)
{
	$scope = dh_view_gender_scope();
	return $scope === NULL || in_array($g, $scope);
}

/* Teacher List link that keeps the sort order (?seating=1) and the "Print only" part (?part=). */
function dh_teacher_list_url($base, $seating, $part)
{
	$q = array();
	if ($seating)
		$q[] = 'seating=1';
	if ($part !== '')
		$q[] = 'part='.$part;
	return $base.($q ? '?'.implode('&amp;', $q) : '');
}

function dh_generate_teacher_list($centre, $course, $seating, $pdf = '')
{
	global $base_url;
	$is_pdf = ($pdf <> '');
	$tl_cp = is_array($course) ? (int) reset($course) : (int) $course;   // the course id, for the hall labels
	// Screen only: start the Cell column hidden when the centre is marked as having
	// no meditation cells (cs_has_cells explicitly 0). Operators can toggle it back.
	$hcv = db_query("select cs_has_cells from dh_center_setting where cs_center=$centre")->fetchField();
	$hide_cell = (!$is_pdf && $hcv !== false && $hcv !== null && (int)$hcv === 0);

	// Screen only: "Print only" choice (?part=). M / F = one side; M1, F2 ... = one AT group
	// of that side (its Old and New sections). Anything else = the whole list, as before.
	$part = $part_g = $part_grp = '';
	if (!$is_pdf && isset($_REQUEST['part']) && is_string($_REQUEST['part'])
		&& preg_match('/^([MF])([0-9]{1,2})?$/', strtoupper(trim($_REQUEST['part'])), $pm))
	{
		$part = $pm[0];
		$part_g = $pm[1];
		$part_grp = isset($pm[2]) ? $pm[2] : '';
	}

	$q = "select ct_type, ct_group, t_code, CONCAT(t_f_name, ' ',t_l_name) as 't_name', t_gender from dh_course_teacher ct left join dh_teacher t on ct_teacher=t_id where ct_course='$course' and ct_status='Confirmed'";
	$t_hand = db_query($q);
	$teacher = array();
	while($t_r = $t_hand->fetchAssoc())
		$teacher[strtoupper($t_r['t_gender'])][$t_r['ct_group']] = $t_r;
	if (!isset($teacher['M']))
		$teacher['M'][1] = isset($teacher['F']) ? $teacher['F'][1] : array('t_name' => '', 't_code' => '');
	if (!isset($teacher['F']))
		$teacher['F'][1] = $teacher['M'][1];

	// Cell and Seat columns follow the course's plan (Main/Group), set on the course page.
	module_load_include('inc', 'dh_manageapp', 'inc/allocate');
	$cp = is_array($course) ? reset($course) : $course;
	$cellcol = (dh_course_plan($cp, 'cell') === 'group') ? 'aa_group_cell' : 'aa_cell';
	$diningcol = (dh_course_plan($cp, 'dining') === 'group') ? 'aa_group_dining' : 'aa_dining';
	$sgrp = (dh_course_plan($cp, 'seat') === 'group');
	$seatlbl = $sgrp ? 'aa_group_seat' : 'aa_seat';
	$seatrow = $sgrp ? 'aa_group_seat_row' : 'aa_seat_row';
	$seatcol = $sgrp ? 'aa_group_seat_col' : 'aa_seat_col';

	$orderby = " order by a_gender, aa_group, a_type desc, IFNULL(ac_teacher,0) desc, IFNULL(t_bhante,0) desc, IFNULL(t_full_t,0) desc, IFNULL(t_sat,0) desc, IFNULL(t_year_appointed,".date("Y").") , IFNULL(ac_60d,0) desc, IFNULL(ac_45d,0) desc, IFNULL(ac_30d,0) desc, IFNULL(ac_20d,0) desc, IFNULL(ac_tsc,0) desc, IFNULL(ac_spl,0) desc, IFNULL(ac_stp,0) desc, IFNULL(ac_10d,0) desc, IFNULL(ac_teen,0) desc, TIMESTAMPDIFF( YEAR, a_dob, CURDATE() ) desc ";
	if ($seating)
		$orderby = " order by a_gender, aa_group, a_type desc, aa_chowky_chair desc, $seatrow asc, $seatcol asc ";

	$course_name = db_query("select c_name from dh_course where c_id=$course")->fetchField();
	$q = "select a_id, a_gender, a_old, a_f_name, a_m_name, a_l_name, concat(a_f_name, ' ',a_m_name, ' ',a_l_name) as 'Full Name', TIMESTAMPDIFF( YEAR, a_dob, CURDATE() ) as 'Age', ac_teen, ac_10d, ac_stp, ac_spl, ac_20d, ac_30d, ac_45d, ac_60d, ac_tsc, ac_teacher, aa_group, aa_acco, aa_section, aa_laundry, GREATEST(aa_chowky, aa_chair) as aa_chowky_chair, aa_valuable, aa_chowky, aa_chair, aa_backrest, aa_seat_aid, a_occupation, a_education, a_lang_discourse, a_lang_1, a_lang_2, a_langs, aa_comment, $cellcol as aa_cell, aa_cell_batch, $diningcol as aa_dining, $seatlbl as aa_seat, IF(a_city is null, a_city_str, c_name) as 'City', ae_pregnant, ae_pregnant_detail, ae_desc_physical, ae_desc_mental, ae_desc_addiction_past, ae_desc_addiction_current, ae_desc_other_technique, ae_desc_other_technique_old, ae_desc_medication, ae_nationality, a_type, t_sat, t_full_t, t_bhante, t_year_appointed from dh_applicant left join dh_applicant_course on a_id=ac_applicant left join dh_applicant_attended on a_id=aa_applicant left join dh_applicant_extra ae on a_id=ae_applicant left join dh_city on a_city=c_id left join dh_teacher t on ( ac_teacher_code = CONCAT(t_code,'-',t_gender ))  where a_course='$course' and a_attended=1 ".dh_view_gender_sql()." $orderby";

	$result = db_query($q);
	$data = array();
	while($r = $result->fetchAssoc())
		$data[strtoupper($r['a_gender'])][$r['a_old']?'old':'new'][$r['aa_group']][] = $r;

	// Column spec: key => [label, class]. Languages / Comments are hide-able.
	$cols = array(
		'sn'       => array('S/N', 'tl-sn'),
		'student'  => array('Student', 'tl-student'),
		'room'     => array('Room', 'tl-room'),
		'age'      => array('Age', 'tl-age'),
		'city'     => array('City', 'tl-city'),
		'courses'  => array('Courses', 'tl-courses'),
		'cell'     => array('Cell', 'tl-cell'),
		'dining'   => array('Dining', 'tl-dining'),
		'seat'     => array('Seat', 'tl-seat'),
		'occ'      => array('Occupation', 'tl-occ'),
		'edu'      => array('Education', 'tl-edu'),
		'langs'    => array('Languages', 'tl-langs'),
		'comments' => array('Comments', 'tl-comments'),
	);
	// Dining column starts hidden (off by default) - see the auto-toggle script below.
	$toggle = array('cell' => 'Cell', 'dining' => 'Dining', 'langs' => 'Languages', 'comments' => 'Comments');
	$ncol = count($cols);

	$gender = array_values(array_filter(array('M', 'F'), 'dh_view_gender_on'));

	// AT groups per shown side (numbered groups only), for the "Print only" row and the PDF name.
	$sides = array();
	foreach ($gender as $g)
	{
		if (!isset($data[$g]))
			continue;
		$grps = array();
		foreach ($data[$g] as $t => $by_group)
			foreach ($by_group as $grp => $rows)
				if (!empty($rows) && ctype_digit((string)$grp))
					$grps[(int)$grp] = TRUE;
		ksort($grps);
		$sides[$g] = array_keys($grps);
	}

	// PDF name (Chrome's "Save as PDF" uses the <title>). The whole list keeps the common
	// course-report name. A "Print only" part gets a short name: side (M/F), group, its AT,
	// start date (2-digit year) and course type without the word "Course", e.g. T-List-M-g1_Ram-Kumar_10-Apr-26_10-Day.
	// A whole side carries the AT's name only when the side has one AT group.
	if ($part === '')
		$dl_name = dh_course_file_basename($centre, $course, 'teacher-list');
	else
	{
		$name_grp = $part_grp;
		if ($name_grp === '' && isset($sides[$part_g]) && count($sides[$part_g]) == 1)
			$name_grp = (string)$sides[$part_g][0];
		$at_nm = ($name_grp !== '' && isset($teacher[$part_g][$name_grp])) ? dh_day0_case(trim($teacher[$part_g][$name_grp]['t_name'])) : '';
		$cr = db_query("select DATE_FORMAT(co.c_start, '%d-%b-%y') as start_day, td.td_val1 from dh_course co
			left join dh_type_detail td on co.c_course_type=td.td_id where co.c_id=:cid", array(':cid' => $course))->fetchAssoc();
		$bits = array('T-List-'.$part_g.($part_grp !== '' ? '-g'.$part_grp : ''), $at_nm, $cr['start_day'],
			preg_replace('/\s*\bcourse\s*$/i', '', (string)$cr['td_val1']));
		$dl_name = implode('_', array_values(array_filter(array_map('application_filename_part', $bits), 'strlen')));
	}
	$out = '<title>'.$dl_name.'</title>';
	$out .= '<style>@import url("'.$base_url.'/sites/all/modules/dh_manageapp/css/teacher-list-v2.css?v='.filemtime(drupal_get_path("module","dh_manageapp")."/css/teacher-list-v2.css").'");</style>';

	$title = '<div class="header-teacher"><div class="title">Teacher List</div>'.
		'<div class="title-head">'.check_plain($course_name).'</div></div>';
	$out .= $title;

	// Screen-only toolbar: seniority/seating sort toggle + column hide/show + "Print only".
	if (!$is_pdf)
	{
		$base = $base_url."/teacher-list/$centre/$course";
		$out .= '<div class="tl-toolbar no-print">';
		$out .= '<span class="grp"><a href="'.$base_url.'/course/'.$centre.'/'.$course.'">&#8592; Back to Course page</a> &middot; '
			.'<a href="#" onclick="window.print();return false;">Print</a></span>';
		$out .= '<span class="grp"><b>Order:</b> '
			.'<a class="'.($seating?'':'active').'" href="'.dh_teacher_list_url($base, 0, $part).'">Seniority</a> &middot; '
			.'<a class="'.($seating?'active':'').'" href="'.dh_teacher_list_url($base, 1, $part).'">Seating plan</a></span>';
		$out .= '<span class="grp"><b>Columns:</b>';
		foreach ($toggle as $key => $lbl)
			$out .= ' <button type="button" class="col-toggle" data-toggle-col="'.$key.'">'.check_plain($lbl).'</button>';
		$out .= '</span>';

		// "Print only" choices: each side that has students (when there are two), and every
		// AT group with its teacher's name (even a side's only group, so every course looks
		// the same) - one teacher's list prints without picking page numbers.
		$opts = array();
		if (count($sides) > 1)
			foreach ($sides as $g => $grps)
				$opts[$g] = ($g == 'M') ? 'Male' : 'Female';
		foreach ($sides as $g => $grps)
		{
			foreach ($grps as $grp)
			{
				$tn = isset($teacher[$g][$grp]) ? trim($teacher[$g][$grp]['t_name']) : '';
				$opts[$g.$grp] = (($g == 'M') ? 'Male' : 'Female').' Group '.$grp.dh_halls_tail($tl_cp, $grp, 'code')
					.' ('.($tn !== '' ? dh_day0_case($tn) : 'unassigned').')';
			}
		}
		if ($opts || $part !== '')
		{
			$out .= '<span class="grp tl-parts"><b>Print only:</b> '
				.'<a class="'.($part === '' ? 'active' : '').'" href="'.dh_teacher_list_url($base, $seating, '').'">All</a>';
			foreach ($opts as $key => $lbl)
				$out .= ' <a class="'.($part === (string)$key ? 'active' : '').'" href="'.dh_teacher_list_url($base, $seating, $key).'">'.check_plain($lbl).'</a>';
			$out .= '</span>';
		}
		$out .= '</div>';
	}

	$type = array('old', 'new');
	$first_block = true;

	foreach($gender as $g)
	{
		if ($part_g !== '' && $g !== $part_g)
			continue;
		foreach ($type as $t)
		{
			if (!isset($data[$g][$t]))
				continue;

			foreach ($data[$g][$t] as $group => $group_data)
			{
				if (empty($group_data))
					continue;
				if ($part_grp !== '' && (string)$group !== $part_grp)
					continue;
				$total = count($group_data);

				// Each AT group starts on its own printed page.
				$brk = $first_block ? '' : ' tl-break';
				$first_block = false;

				$at = isset($teacher[$g][$group]) ? $teacher[$g][$group] : array('t_name' => '', 't_code' => '');
				$at_name = trim($at['t_name']) !== '' ? check_plain(dh_day0_case($at['t_name'])).' ['.check_plain($at['t_code']).']' : '(unassigned)';

				// Every group after the first starts with the list title again (the first
				// one has it at the top of the page), so each printed group is labelled.
				$out .= '<div class="tl-block'.$brk.'">'.($brk ? $title : '').'<div class="tl-scroll"><table class="table-teacher-list"><colgroup>';
				foreach ($cols as $c)
					$out .= '<col class="'.$c[1].'">';
				$out .= '</colgroup><thead>';
				$out .= '<tr><th class="tl-groupinfo" colspan="'.$ncol.'">'
					.'<span class="at">AT: '.$at_name.'</span><span class="sep">|</span>'
					.(($g=='M')?'Male':'Female').'<span class="sep">|</span>'.ucfirst($t)
					.'<span class="sep">|</span>Group '.check_plain($group).check_plain(dh_halls_tail($tl_cp, $group, 'name'))
					.'<span class="sep">|</span><span class="cnt">'.$total.' total</span></th></tr>';
				$out .= '<tr>';
				foreach ($cols as $key => $c)
				{
					$lbl = check_plain($c[0]);
					if (isset($toggle[$key]))
						$lbl = '<span class="tlc">'.$lbl.'</span>';
					$out .= '<th class="'.$c[1].'">'.$lbl.'</th>';
				}
				$out .= '</tr></thead><tbody>';

				$i = 1;
				foreach ($group_data as $r)
				{
					// Student name (title-cased, NULL-safe) + teacher/sevak suffix.
					$name = check_plain(dh_day0_name($r));
					if ($r['ac_teacher'])
					{
						if ($r['t_bhante'])       $code = 'BT';
						elseif ($r['t_full_t'])   $code = 'T';
						elseif ($r['t_sat'])      $code = 'SAT';
						else                      $code = 'AT';
						$yr = trim($r['t_year_appointed']);
						$sfx = $code.($yr !== '' ? '-'.$yr : '');   // no dangling dash when year is blank
						$name .= ' <b>('.check_plain($sfx).')</b>';
					}
					if (strtolower($r['a_type']) == 'sevak')
						$name .= ' <b>(Sevak)</b>';

					$courses = '';
					foreach (array('ac_10d'=>'10D','ac_stp'=>'STP','ac_spl'=>'SPL','ac_tsc'=>'TSC','ac_20d'=>'20D','ac_30d'=>'30D','ac_45d'=>'45D','ac_60d'=>'60D') as $f => $cl)
						if (!empty($r[$f]))
							$courses .= '<b>'.$cl.':</b>'.check_plain($r[$f]).' ';

					if ($r['aa_cell_batch'] !== null && $r['aa_cell_batch'] >= 1)
						$cellno = check_plain($r['aa_cell'].' ('.($r['aa_cell_batch']+1).')');
					else
						$cellno = check_plain($r['aa_cell']);

					// Comments: keep labels, sentence-case the shouty free-text pieces.
					$cm = '';
					if (trim($r['ae_nationality']) !== '')
						$cm .= 'Nationality: '.check_plain(dh_day0_case(trim($r['ae_nationality']))).'<br>';
					if ($g == 'F' && $r['ae_pregnant'])
						$cm .= 'Pregnant: '.check_plain($r['ae_pregnant_detail']).' ';
					$pieces = array();
					foreach (array('ae_desc_physical','ae_desc_mental','ae_desc_addiction_past','ae_desc_addiction_current','ae_desc_medication','ae_desc_other_technique') as $f)
						if (trim($r[$f]) !== '')
							$pieces[] = check_plain(dh_day0_sentence(trim($r[$f])));
					if (trim($r['aa_comment']) !== '')
						$pieces[] = check_plain(dh_day0_sentence(trim($r['aa_comment'])));
					$cm .= implode(' ', $pieces);

					$cell = array(
						'sn'       => $i++,
						'student'  => $name,
						'room'     => check_plain(trim($r['aa_section'].'-'.$r['aa_acco'], '-')),
						'age'      => check_plain($r['Age']),
						'city'     => check_plain(dh_day0_case($r['City'])),
						'courses'  => trim($courses),
						'cell'     => $cellno,
						'dining'   => check_plain($r['aa_dining']),
						'seat'     => check_plain($r['aa_seat']).dh_seat_aid_pill($r, 'tl-br').(!empty($r['aa_backrest']) ? '<span class="tl-br" title="Backrest">BR</span>' : ''),
						'occ'      => check_plain(dh_day0_case($r['a_occupation'])),
						'edu'      => check_plain(trim($r['a_education'])),
						'langs'    => check_plain(dh_day0_langs($r['a_lang_discourse'].','.$r['a_langs'])),
						'comments' => $cm,
					);

					$out .= '<tr>';
					foreach ($cols as $key => $c)
					{
						$v = isset($cell[$key]) ? $cell[$key] : '';
						if (isset($toggle[$key]))
							$v = '<span class="tlc">'.$v.'</span>';
						$out .= '<td class="'.$c[1].'">'.$v.'</td>';
					}
					$out .= '</tr>';
				}
				$out .= '</tbody></table></div></div>';
			}
		}
	}
	// A "Print only" link for a part that no longer has students (e.g. an old bookmark).
	if ($part !== '' && $first_block)
		$out .= '<p class="tl-empty no-print">No students in this part. <a href="'.dh_teacher_list_url($base, $seating, '').'">Show all</a></p>';

	if ($is_pdf)
	{
		if (dh_halls_course_map($tl_cp))
			$out = '<meta charset="utf-8">' . $out;   // the hall tail has a UTF-8 middle dot; only at hall centres
		create_pdf_from_html($out, $pdf);
		return;
	}

	// Self-contained column hide/show (no jQuery). Collapses the <col> width and
	// hides the cell-content wrapper so no width or row-height is reserved.
	$out .= '<script>
document.addEventListener("click", function(e){
	var b = e.target.closest ? e.target.closest("[data-toggle-col]") : null;
	if (!b) return;
	var hide = b.classList.toggle("off");
	var els = document.querySelectorAll(".tl-" + b.getAttribute("data-toggle-col"));
	for (var i = 0; i < els.length; i++) {
		var el = els[i];
		if (el.tagName === "COL") { el.style.width = hide ? "0" : ""; continue; }
		el.style.paddingLeft = el.style.paddingRight = hide ? "0" : "";
		var w = el.querySelector(".tlc");
		if (w) w.style.display = hide ? "none" : "";
	}
});
</script>';
	if ($hide_cell)
		$out .= '<script>(function(){var b=document.querySelector(\'[data-toggle-col="cell"]\');if(b)b.click();})();</script>';
	// Dining column is off by default (operator can toggle on).
	$out .= '<script>(function(){var b=document.querySelector(\'[data-toggle-col="dining"]\');if(b)b.click();})();</script>';
	print $out;
	exit;
}


function dh_generate_manager_list($centre, $course, $pdf = '')
{
	global $base_url;
	$is_pdf = ($pdf <> '');
	// Screen only: start the Cell column hidden when the centre has no meditation
	// cells (cs_has_cells explicitly 0). Operators can toggle it back on.
	$hcv = db_query("select cs_has_cells from dh_center_setting where cs_center=$centre")->fetchField();
	$hide_cell = (!$is_pdf && $hcv !== false && $hcv !== null && (int)$hcv === 0);
	$dl_name = dh_course_file_basename($centre, $course, 'manager-list');
	$out = '<title>'.$dl_name.'</title>';
	$out .= '<style>@import url("'.$base_url.'/sites/all/modules/dh_manageapp/css/manager-list-v2.css?v='.filemtime(drupal_get_path("module","dh_manageapp")."/css/manager-list-v2.css").'");</style>';

	$q = "select ct_type, ct_group, t_code, CONCAT(t_f_name, ' ',t_l_name) as 't_name', t_gender from dh_course_teacher ct left join dh_teacher t on ct_teacher=t_id where ct_course='$course' and ct_status='Confirmed'";
	$t_hand = db_query($q);
	$teacher_m = array();
	while($t_r = $t_hand->fetchAssoc())
		$teacher_m[strtoupper($t_r['t_gender'])][$t_r['ct_group']] = $t_r;
	if (!isset($teacher_m['F']) && isset($teacher_m['M']))
		$teacher_m['F'][1] = $teacher_m['M'][1];

	// Per-gender AT list (shown above each block).
	$t_info = array();
	foreach (array('M', 'F') as $g)
	{
		if (!isset($teacher_m[$g]))
			continue;
		$parts = array();
		foreach ($teacher_m[$g] as $value)
			$parts[] = '<span class="at">'.check_plain(dh_day0_case($value['t_name'])).' <span class="code">['.check_plain($value['t_code']).']</span></span>';
		$t_info[$g] = '<div class="ml-teachers"><span class="lbl">Teachers</span>'.implode('', $parts).'</div>';
	}

	$course_name = db_query("select c_name from dh_course where c_id=$course")->fetchField();
	// Cell and Seat columns follow the course's plan (Main/Group), set on the course page.
	module_load_include('inc', 'dh_manageapp', 'inc/allocate');
	$cp = is_array($course) ? reset($course) : $course;
	$cellcol = (dh_course_plan($cp, 'cell') === 'group') ? 'aa_group_cell' : 'aa_cell';
	$diningcol = (dh_course_plan($cp, 'dining') === 'group') ? 'aa_group_dining' : 'aa_dining';
	$sgrp = (dh_course_plan($cp, 'seat') === 'group');
	$seatlbl = $sgrp ? 'aa_group_seat' : 'aa_seat';
	$seatrow = $sgrp ? 'aa_group_seat_row' : 'aa_seat_row';
	$seatcol = $sgrp ? 'aa_group_seat_col' : 'aa_seat_col';
	$q = "select a_id, a_gender, a_old, a_type, a_f_name, a_m_name, a_l_name, concat(a_f_name, ' ',a_m_name, ' ',a_l_name) as 'Full Name', TIMESTAMPDIFF( YEAR, a_dob, CURDATE() ) as 'Age', aa_group, aa_acco, aa_section, aa_laundry, aa_chowky, aa_valuable, aa_chowky, aa_chair, aa_backrest, aa_seat_aid, a_emergency_name, a_emergency_relation, a_emergency_num, a_langs, aa_comment, $cellcol as aa_cell, aa_cell_batch, $diningcol as aa_dining, $seatlbl as aa_seat, $seatrow as aa_seat_row, $seatcol as aa_seat_col, c_name, a_conf_no from dh_applicant left join dh_applicant_attended on a_id=aa_applicant left join dh_city on a_city=c_id where a_course='$course' and a_attended=1 order by a_type desc, a_f_name, a_m_name, a_l_name";
	$result = db_query($q);
	$data = array();
	while($r = $result->fetchAssoc())
		$data[strtoupper($r['a_gender'])][] = $r;

	$cols = array(
		'sn'      => array('S/N', 'ml-sn'),
		'student' => array('Student', 'ml-student'),
		'age'     => array('Age', 'ml-age'),
		'room'    => array('Room', 'ml-room'),
		'ename'   => array('Emergency Contact', 'ml-ename'),
		'enum'    => array('Emergency No.', 'ml-enum'),
		'cell'    => array('Cell', 'ml-cell'),
		'dining'  => array('Dining', 'ml-dining'),
		'seat'    => array('Seat', 'ml-seat'),
		'conf'    => array('Conf No', 'ml-conf'),
		'set'     => array('Set', 'ml-set'),
	);
	// Cell hide-able as before; the (single, plan-aware) Dining column is hide-able and OFF by default.
	$toggle = array('cell' => 'Cell', 'dining' => 'Dining');
	$ncol = count($cols);

	$title = '<div class="header-manager"><div class="title">Manager List</div>'.
		'<div class="title-head">'.check_plain($course_name).'</div></div>';
	$out .= $title;

	// Screen-only toolbar: column hide/show (e.g. Cell, for centres without cells).
	if (!$is_pdf)
	{
		$out .= '<div class="ml-toolbar no-print">';
		$out .= '<span class="grp"><a href="'.$base_url.'/course/'.$centre.'/'.$course.'">&#8592; Back to Course page</a> &middot; '
			.'<a href="#" onclick="window.print();return false;">Print</a></span>';
		$out .= '<span class="grp"><b>Columns:</b>';
		foreach ($toggle as $key => $lbl)
			$out .= ' <button type="button" class="col-toggle" data-toggle-col="'.$key.'">'.check_plain($lbl).'</button>';
		$out .= '</span></div>';
	}

	$first_block = true;
	foreach (array('M', 'F') as $g)
	{
		if (empty($data[$g]))
			continue;
		$total = count($data[$g]);
		$brk = $first_block ? '' : ' ml-break';
		$first_block = false;

		// The second section (Female) starts with the list title again (the first one
		// has it at the top of the page), so each printed section is labelled.
		$out .= '<div class="ml-block'.$brk.'">'.($brk ? $title : '').'<div class="ml-scroll"><table class="table-manager-list"><colgroup>';
		foreach ($cols as $c)
			$out .= '<col class="'.$c[1].'">';
		$out .= '</colgroup><thead>';
		$out .= '<tr><th class="ml-groupinfo" colspan="'.$ncol.'">'
			.(($g=='M')?'Male':'Female').'<span class="sep">|</span><span class="cnt">'.$total.' total</span></th></tr>';
		if (!empty($t_info[$g]))
			$out .= '<tr><th class="ml-groupinfo" colspan="'.$ncol.'" style="padding-top:0;font-weight:normal">'.$t_info[$g].'</th></tr>';
		$out .= '<tr>';
		foreach ($cols as $key => $c)
		{
			$lbl = check_plain($c[0]);
			if (isset($toggle[$key]))
				$lbl = '<span class="mlc">'.$lbl.'</span>';
			$out .= '<th class="'.$c[1].'">'.$lbl.'</th>';
		}
		$out .= '</tr></thead><tbody>';

		$i = 1;
		foreach ($data[$g] as $r)
		{
			$name = check_plain(dh_day0_name($r));
			if ($r['a_type'] == 'Sevak')
				$name .= ' <b>(Sevak)</b>';

			$en = trim($r['a_emergency_name']);
			$er = trim($r['a_emergency_relation']);
			// Relation words (Son/Wife/Brother...) are always safe to title-case.
			$ename = ($en !== '') ? check_plain(dh_day0_case($en)).($er !== '' ? ' ('.check_plain(mb_convert_case($er, MB_CASE_TITLE, 'UTF-8')).')' : '') : '';

			if ($r['aa_cell_batch'] !== null && $r['aa_cell_batch'] >= 1)
				$cellno = check_plain($r['aa_cell'].' ('.($r['aa_cell_batch']+1).')');
			else
				$cellno = check_plain($r['aa_cell']);

			$code = isset($teacher_m[$g][$r['aa_group']]['t_code']) ? trim($teacher_m[$g][$r['aa_group']]['t_code']) : '';

			$cell = array(
				'sn'      => $i++,
				'student' => $name,
				'age'     => check_plain($r['Age']),
				'room'    => check_plain(trim($r['aa_section'].'-'.$r['aa_acco'], '-')),
				'ename'   => $ename,
				'enum'    => check_plain($r['a_emergency_num']),
				'cell'    => $cellno,
				'dining'  => check_plain($r['aa_dining']),
				'seat'    => check_plain($r['aa_seat']).dh_seat_aid_pill($r, 'ml-br').(!empty($r['aa_backrest']) ? '<span class="ml-br" title="Backrest">BR</span>' : ''),
				'conf'    => check_plain($r['a_conf_no']),
				'set'     => $code !== '' ? check_plain($code) : '',
			);

			$out .= '<tr>';
			foreach ($cols as $key => $c)
			{
				$v = isset($cell[$key]) ? $cell[$key] : '';
				if (isset($toggle[$key]))
					$v = '<span class="mlc">'.$v.'</span>';
				$out .= '<td class="'.$c[1].'">'.$v.'</td>';
			}
			$out .= '</tr>';
		}
		$out .= '</tbody></table></div></div>';
	}

	if ($is_pdf)
	{
		create_pdf_from_html($out, $pdf);
		return;
	}

	// Self-contained column hide/show (no jQuery): collapse the <col> width and
	// hide the cell-content wrapper so no width or row-height is reserved.
	$out .= '<script>
document.addEventListener("click", function(e){
	var b = e.target.closest ? e.target.closest("[data-toggle-col]") : null;
	if (!b) return;
	var hide = b.classList.toggle("off");
	var els = document.querySelectorAll(".ml-" + b.getAttribute("data-toggle-col"));
	for (var i = 0; i < els.length; i++) {
		var el = els[i];
		if (el.tagName === "COL") { el.style.width = hide ? "0" : ""; continue; }
		el.style.paddingLeft = el.style.paddingRight = hide ? "0" : "";
		var w = el.querySelector(".mlc");
		if (w) w.style.display = hide ? "none" : "";
	}
});
</script>';
	if ($hide_cell)
		$out .= '<script>(function(){var b=document.querySelector(\'[data-toggle-col="cell"]\');if(b)b.click();})();</script>';
	// Dining column is off by default (operator can toggle on).
	$out .= '<script>(function(){var b=document.querySelector(\'[data-toggle-col="dining"]\');if(b)b.click();})();</script>';
	print $out;
	exit;
}

/**
 * Resolve where a gender's chowky block sits: 'left', 'right' or 'back'.
 * $cfgval is the configured ChowkyPosition (may be empty). When unset, keep the
 * historical behaviour: the side implied by the seat direction.
 */
function dh_chowky_position($cfgval, $direction)
{
	$p = strtolower(trim((string)$cfgval));
	if ($p == 'left' || $p == 'right' || $p == 'back')
		return $p;
	return ($direction == LEFT_TO_RIGHT) ? 'right' : 'left';
}


/**
 * Resolve a gender's seat direction from config: 'right' aligns seats to the
 * right (LEFT_TO_RIGHT), 'left' to the left (RIGHT_TO_LEFT). Anything else keeps
 * $default_dir (the historical direction implied by which side the gender is on).
 */
function dh_seat_direction($cfgval, $default_dir)
{
	$v = strtolower(trim((string)$cfgval));
	if ($v == 'right') return LEFT_TO_RIGHT;
	if ($v == 'left')  return RIGHT_TO_LEFT;
	return $default_dir;
}


/**
 * Assemble the seats + chowky blocks for one gender according to $position:
 * 'back' puts chowky as a full-width block above the seats; 'left'/'right' keep
 * it as a side column.
 */
function dh_layout_seats_chowky($out_seats, $out_chowky, $position)
{
	if ($position == 'back')
		return '<div class="chowky-back">'.$out_chowky.'</div>'.$out_seats;
	if ($position == 'left')
		return $out_chowky.$out_seats;
	return $out_seats.$out_chowky;
}


/**
 * Validate a Seating Configuration string. Returns an array of human-readable
 * problems (empty array = OK). Only clearly-wrong values are flagged; unknown
 * keys are ignored so existing configs keep working.
 */
function dh_validate_seat_config($settings)
{
	if (!is_string($settings) || trim($settings) === '')
		return array('The Seating Configuration is empty.');
	$ini = @parse_ini_string($settings, true, INI_SCANNER_RAW);
	if (!is_array($ini))
		return array('The Seating Configuration could not be read. Check the format: [RIGHT] / [LEFT] sections with "key = value" lines.');

	$sections = array();
	foreach ($ini as $s => $keys)
		$sections[strtoupper($s)] = $keys;

	$errors = array();
	if (!isset($sections['LEFT']) && !isset($sections['RIGHT']))
		$errors[] = 'Missing [RIGHT] (Male) and/or [LEFT] (Female) section.';

	foreach ($sections as $sname => $keys)
	{
		if (!is_array($keys)) continue;
		foreach ($keys as $k => $v)
		{
			// Classify by the key name, ignoring any GROUP<n>- prefix. Only the
			// placement keys are value-checked: numeric keys (SeatsPerRow etc.) are
			// left alone because the plans already tolerate 0 / blank (they clamp),
			// and many existing centres rely on that.
			$base = $k;
			if (preg_match('/^group\s*[0-9a-z]+-(.+)$/i', $k, $m)) $base = $m[1];
			$bl = strtolower(trim($base));
			$vt = trim((string)$v);
			if ($bl === 'chowkyposition')
			{
				if (!in_array(strtolower($vt), array('left', 'right', 'back')))
					$errors[] = "[$sname] $k must be left, right or back (got \"$vt\").";
			}
			elseif ($bl === 'seatdirection')
			{
				if (!in_array(strtolower($vt), array('left', 'right')))
					$errors[] = "[$sname] $k must be left or right (got \"$vt\").";
			}
		}
	}

	// Each side that is defined must carry an (un-prefixed) SeatsPerRow line.
	// This catches typos like "SeatsPerRw" that would otherwise be ignored.
	foreach (array('RIGHT', 'LEFT') as $sn)
	{
		if (!isset($sections[$sn]) || !is_array($sections[$sn])) continue;
		$has_spr = false;
		foreach ($sections[$sn] as $k => $v)
		{
			if (preg_match('/^group/i', $k)) continue;   // ignore GROUP<n>- keys
			if (strtolower(trim($k)) === 'seatsperrow') { $has_spr = true; break; }
		}
		if (!$has_spr)
			$errors[] = "[$sn] has no SeatsPerRow line (each side needs one - check for a typo in the key name).";
	}

	return $errors;
}


/**
 * Print (or PDF) a "settings are not correct" page listing the problems, then
 * exit. Used by the seating plans when dh_validate_seat_config() fails.
 */
function dh_seat_config_error_output($centre, $errors, $pdf = '', $course = 0)
{
	global $base_url;
	$cid = is_array($course) ? reset($course) : $course;
	$dl_name = $cid ? dh_course_file_basename($centre, $cid, 'seating') : 'seating';
	$out = '<html><head><title>'.$dl_name.'</title>';
	$out .= '<style>@import url("'.$base_url.'/sites/all/modules/dh_manageapp/css/seating.css?v='.filemtime(drupal_get_path("module","dh_manageapp")."/css/seating.css").'");</style>';
	$out .= '</head><body>';
	$out .= '<div class="helptext">';
	$out .= '<h2>Seating settings are not correct</h2>';
	$out .= '<p>Please correct the <b>Seating Configuration</b> in '.l('Center Settings', 'centre/'.$centre.'/edit').', then open the seating plan again.</p>';
	if (!empty($errors))
	{
		$out .= '<ul>';
		foreach ($errors as $e)
			$out .= '<li>'.check_plain($e).'</li>';
		$out .= '</ul>';
	}
	$out .= '</div></body></html>';

	if ($pdf <> '')
		create_pdf_from_html($out, $pdf);
	else
	{
		print $out;
		exit;
	}
}


/* The separator shown between the room and the dormitory cell (e.g. F-5 [home] 7):
   a small filled-grey house icon. Inline SVG so it is self-contained and prints
   crisply in black & white. */
function dh_room_cell_sep()
{
	return ' <span class="rc-sep"><svg width="11" height="11" viewBox="0 0 16 16" xmlns="http://www.w3.org/2000/svg">'
		.'<g fill="none" stroke="#555" stroke-width="1.1" stroke-linejoin="round" stroke-linecap="round">'
		.'<path d="M1.7 8.3 L8 2.8 L14.3 8.3"/><path d="M3.5 8 V13.5 H12.5 V8"/>'
		.'<rect x="6.8" y="9.9" width="2.4" height="3.6"/></g></svg></span> ';
}

/* Page header for a seating-plan page: the centered title, flanked by a "field
   key" that reuses the empty space on either side of the title. On the left, a
   tinted sample cell (same classes as a real cell, so it looks identical) shows
   what each position means; on the right, a short decoder for the codes. The
   legend is outside any .sortable/.bg-table grid, so the plan JS never treats it
   as a draggable/counted seat. $title_class is 'teacher-seat' (main plan) or
   'group-title' (group plan). */
function dh_seat_plan_header($title_html, $title_class = 'teacher-seat')
{
	$legend = '<div class="seat-legend">'
		.'<div class="ui-state-default legend-cell">'
		.'<div class="s-seat-no"><div class="seat-no"><span class="seatnumber">Seat</span></div></div>'
		.'<div class="s-acco">Room'.dh_room_cell_sep().'Cell</div>'
		.'<div class="s-cell"></div>'
		.'<div class="s-name">Name</div>'
		.'<div class="s-old-student">(O) s:_ L:_</div>'
		.'<div class="s-age">Age</div>'
		.'<div class="s-backrest s-backrest-yes"></div>'
		.'</div></div>';
	$sep = ' <span class="rc-sep">&bull;</span> ';
	$note = '<div class="legend-note">(O) old student'.$sep.'s: short courses'.$sep.'L: long courses'.$sep.'<span class="legend-bar"></span> backrest'.$sep.'<span class="legend-aid">CW</span> chowky'.$sep.'<span class="legend-aid">CH</span> chair'.$sep.'<span class="legend-swatch"></span> shaded name = teacher</div>';
	return '<div class="plan-header">'
		.$legend
		.'<div class="'.$title_class.' plan-header-title">'.$title_html.'</div>'
		.$note
		.'</div><div style="clear:both"></div>';
}

/**
 * Extra room in each seat-grid row for the section PDF. The PDF shrinks the plan
 * with CSS zoom, but wkhtmltopdf keeps each seat's 1px left and right borders at
 * full size, so a shrunk seat is about 2*(1-zoom) px wider than its share. A grid
 * row (dh_render_seat_grid: cols*142 + 6 px) has only 6px to spare, so a wide
 * grid then held one seat fewer per row: the first seat was left empty and every
 * row moved by one seat. This widens each grid list (seat numbers and people
 * alike, so they stay lined up) by ceil(2*(1-zoom)/zoom) + 1 px per seat. Only
 * when the plan is shrunk; the page itself is never changed.
 */
function dh_seat_pdf_grid_slack($html, $zoom)
{
	if ($zoom >= 1 || $zoom <= 0)
		return $html;
	$per_seat = (int) ceil(2 * (1 - $zoom) / $zoom) + 1;
	return preg_replace_callback('#(<ul class="(?:sortable|bg-table)-[mf]" style="width:)(\d+)px#', function ($m) use ($per_seat) {
		$cols = max(1, (int) round(((int) $m[2] - 6) / 142));
		return $m[1].((int) $m[2] + $cols * $per_seat).'px';
	}, $html);
}

/**
 * Print ONE section (Male, Female, or one group x gender) of a seating plan as a
 * real A4 PDF, scaled to fill the sheet. Renders the WHOLE plan exactly as the
 * on-screen page (identical HTML/CSS, so seat cells, name truncation and chowky
 * labels are byte-for-byte the same) and only appends a stylesheet that hides the
 * other sections + screen-only controls and zooms the requested section to fill.
 * Orientation and zoom come from the section's measured content box; wkhtmltopdf
 * honours CSS zoom, unlike the browser's own print. Route:
 * seating-section-pdf/%centre_id/%course_id?sec=<id>&plan=main|group
 */
function dh_seating_section_pdf()
{
	$centre = (int) arg(1);
	$course = (int) arg(2);
	$sec = isset($_REQUEST['sec']) ? $_REQUEST['sec'] : '';
	$plan = (isset($_REQUEST['plan']) && $_REQUEST['plan'] == 'group') ? 'group' : 'main';
	// sheets: 1 = single A4 (default, unchanged); 2 or 4 = tile the plan across that
	// many A4 sheets (bigger/readable, taped together).
	$sheets = (isset($_REQUEST['sheets']) && in_array($_REQUEST['sheets'], array('2', '4'), true)) ? (int) $_REQUEST['sheets'] : 1;
	if ($sec === '')
		return MENU_NOT_FOUND;

	// Mirror the seating dispatcher's combined-seat pairing.
	$other = db_query("select c_combined_seat_course from dh_course where c_id=:c", array(':c' => $course))->fetchField();
	$course_arg = ($other > 0) ? array($course, (int) $other) : array($course);

	// Section id goes into both an XPath predicate and a CSS selector - keep it safe.
	if (!preg_match('/^[A-Za-z0-9_]+$/', $sec))
		return MENU_NOT_FOUND;

	// Render the whole plan to HTML exactly as the on-screen page (same content,
	// same CSS). We do NOT rebuild or re-serialise the section; we only ADD a
	// stylesheet that hides the other sections and zooms the requested one to fill
	// the sheet, so every seat cell renders byte-for-byte like the page.
	if ($plan == 'group')
		$html = dh_generate_group_seating_plan($centre, $course_arg, '', TRUE);
	else
		$html = dh_generate_seating_plan($centre, $course_arg, '', FALSE, TRUE);

	// Measure the target section (read-only) to choose orientation + zoom.
	$doc = new DOMDocument();
	@$doc->loadHTML('<?xml encoding="utf-8"?>' . $html);
	$xp = new DOMXPath($doc);
	$nodes = $xp->query("//*[contains(concat(' ', normalize-space(@class), ' '), ' seat-section ') and @data-section='" . $sec . "']");
	if (!$nodes->length)
		return MENU_NOT_FOUND;
	$node = $nodes->item(0);
	$sec_label = $node->getAttribute('data-section-label');
	if ($node->getAttribute('data-section-title') !== '')
		$sec_label = $node->getAttribute('data-section-title');   // group sections: the label with the hall name

	// Grid width from the bg-table inline styles (exact). A side chowky adds to the
	// width; a "back" chowky stacks, so width = the widest grid. Used to cap the
	// header so its fixed 1000px title can't balloon the section's measured width.
	$isBack = $xp->query(".//*[contains(@class,'chowky-back')]", $node)->length > 0;
	$widths = array();
	foreach ($xp->query(".//ul[contains(@class,'bg-table')]", $node) as $ul)
		$widths[] = preg_match('/width:(\d+)px/', $ul->getAttribute('style'), $m) ? (int) $m[1] : 0;
	if (!$widths) $widths = array(760);
	$cw = $isBack ? max($widths) : (array_sum($widths) + count($widths) * 15);   // +15px margin/grid

	// Override stylesheet (optionally with a zoom). The page's own HTML/CSS AND
	// scripts stay intact - the name-shortening JS must run so names abbreviate
	// exactly as on the page. We only: hide the other sections + screen controls,
	// keep the chowky beside the main grid (nowrap) while letting cell text wrap
	// normally, and cap the header to the grid width.
	$s = '.seat-section[data-section="' . $sec . '"]';
	$mk_css = function ($zoom, $pad_top, $pad_left, $tw) use ($s) {
		$z = ($zoom !== null) ? 'zoom:' . $zoom . ';' : '';
		return '<style>'
			. '.no-print,.dh-page-sep,.footer,.group-empty{display:none!important}'
			. 'img{display:none!important}'
			// A forced page-break (even on a display:none group page) spawns a phantom
			// blank page - neutralise every break so only the shown section prints.
			. '.seat-section,.group-page,.footer,.dh-page-sep{page-break-before:auto!important;page-break-after:auto!important}'
			. '.seat-section{display:none!important}'
			// Centre the section on the page with computed top+left pads (zoom scales
			// from the top-left, so text-align centring would skew - pads are exact).
			// position:relative keeps the absolute legend anchored to the section.
			. 'body{margin:0;padding-top:' . $pad_top . 'pt;padding-left:' . $pad_left . 'pt}'
			. $s . '{display:block!important;position:relative!important;page-break-before:auto!important;white-space:nowrap!important;margin:0!important;' . $z . '}'
			. $s . ' .plan-header,' . $s . ' .plan-header-title,' . $s . ' .group-title{margin-top:0!important}'   // no top offset -> exact height
			. $s . ' .main-div,' . $s . ' .chowky-div,' . $s . ' .plan-header{white-space:normal!important}'
			. $s . ' .plan-header,' . $s . ' .plan-header-title,' . $s . ' .group-title{width:' . $tw . 'px!important;max-width:' . $tw . 'px!important;box-sizing:border-box}'
			. '</style>';
	};

	// Pass 1: measure the real rendered section (scripts run, names shortened). The
	// title is capped to the grid-sum width so its fixed 1000px can't inflate the
	// measurement of a narrow section.
	$meas_html = preg_replace('#</head>#i', $mk_css(null, 0, 0, $cw) . '</head>', $html, 1);
	list($w_pt, $h_pt) = dh_html_content_bbox_pt($meas_html);

	// For the final render, let the title span the section's true measured width
	// (px = pt / 0.75) instead of the narrower grid-sum, so a course name with room
	// to spare doesn't wrap. Never narrower than the grid-sum.
	$title_w = ($w_pt > 1) ? max($cw, (int) round($w_pt / 0.75)) : $cw;

	$outstub = tempnam(sys_get_temp_dir(), 'DIPI-SEC');   // 0-byte stub; append .pdf, clean both
	$tmp = $outstub . '.pdf';
	$name_suffix = '';

	if ($sheets == 1) {
		// -------- single A4: fill + centre (unchanged behaviour) --------
		$long = 807.9; $short = 561.3;                // A4 printable pt (6mm margins)
		if ($w_pt > 1 && $h_pt > 1) {
			$zl = min($long / $w_pt, $short / $h_pt); // fill in landscape
			$zp = min($short / $w_pt, $long / $h_pt); // fill in portrait
			if ($zl >= $zp) { $orientation = 'Landscape'; $zoom = $zl; }
			else            { $orientation = 'Portrait';  $zoom = $zp; }
		} else {
			$orientation = 'Landscape'; $zoom = 1;
		}
		$zoom = $zoom * 0.95;
		if ($zoom > 4)    $zoom = 4;
		if ($zoom < 0.05) $zoom = 0.05;
		$zoom = round($zoom, 3);
		$page_w = ($orientation == 'Landscape') ? $long : $short;
		$page_h = ($orientation == 'Landscape') ? $short : $long;
		$pad_top  = round(max(0, ($page_h - $h_pt * $zoom) / 2), 1);
		$pad_left = round(max(0, ($page_w - $w_pt * $zoom) / 2), 1);
		$full = preg_replace('#</head>#i', $mk_css($zoom, $pad_top, $pad_left, $title_w) . '</head>', dh_seat_pdf_grid_slack($html, $zoom), 1);
		if ($node->getAttribute('data-section-title') !== '')
			$full = preg_replace('#<head>#i', '<head><meta charset="utf-8">', $full, 1);   // hall tail has a UTF-8 middle dot
		create_pdf_from_html_a4($full, $tmp, $orientation);
	} else {
		// -------- N A4 sheets: fill an overlapping tile-grid canvas, then tile --------
		// Pick the grid + tile orientation that scales the plan largest; the canvas is
		// (cols*tile - overlaps) so adjacent A4 windows share a 20mm strip. The join
		// (fold line + blue diamonds) is in the MIDDLE of that strip, 10mm in from the
		// joining edge of both sheets, so a printer that leaves up to ~9mm blank at the
		// paper edge still prints the join marks and loses no part of the plan.
		$A4w = 595.28; $A4h = 841.89; $ov = 56.69;    // A4 pt; 20mm overlap
		$grids = ($sheets == 4) ? array(array(2, 2)) : array(array(2, 1), array(1, 2));   // 4 sheets = a simple 2x2
		$mrg = 60;   // ~21mm reserved outer band for the layout map + join line/marks (off the plan)
		$best = null;
		foreach ($grids as $g) {
			foreach (array(array($A4w, $A4h), array($A4h, $A4w)) as $t) {   // portrait / landscape tile
				$Wc = $g[0] * $t[0] - ($g[0] - 1) * $ov;
				$Hc = $g[1] * $t[1] - ($g[1] - 1) * $ov;
				// Fill within the margin band so the plan never reaches the outer edge.
				$z = ($w_pt > 1 && $h_pt > 1) ? min(($Wc - 2 * $mrg) / $w_pt, ($Hc - 2 * $mrg) / $h_pt) : 1;
				if ($best === null || $z > $best['z'])
					$best = array('z' => $z, 'cols' => $g[0], 'rows' => $g[1], 'tw' => $t[0], 'th' => $t[1], 'Wc' => $Wc, 'Hc' => $Hc);
			}
		}
		$zoom = $best['z'] * 0.95;
		if ($zoom > 8)    $zoom = 8;
		if ($zoom < 0.05) $zoom = 0.05;
		$zoom = round($zoom, 3);
		$pad_top  = round(max(0, ($best['Hc'] - $h_pt * $zoom) / 2), 1);
		$pad_left = round(max(0, ($best['Wc'] - $w_pt * $zoom) / 2), 1);
		$full = preg_replace('#</head>#i', $mk_css($zoom, $pad_top, $pad_left, $title_w) . '</head>', dh_seat_pdf_grid_slack($html, $zoom), 1);
		if ($node->getAttribute('data-section-title') !== '')
			$full = preg_replace('#<head>#i', '<head><meta charset="utf-8">', $full, 1);   // hall tail has a UTF-8 middle dot

		// Assembly aid. Every tile is in the top or bottom row (grids are 2x1/1x2/2x2),
		// so labels sit in the top/bottom outer band - never on the plan or a seam.
		$cols = $best['cols']; $rows = $best['rows']; $tw = $best['tw']; $th = $best['th'];
		$N = $cols * $rows;
		$labels = '';
		// Keep the sheet label and the blue diamonds this far from the OUTER paper edge
		// (10mm): printers leave up to ~6mm blank there, so marks nearer the edge get cut.
		$safe = 28.35;

		// Per sheet: a big number + a small layout map (all sheets numbered in the
		// order to place them; THIS sheet filled green) so the operator sees at a
		// glance which sheet it is and where it goes. Map and text sit SIDE BY SIDE
		// (not stacked) so the label is short enough to sit $safe in from the edge
		// and still stay off the plan.
		for ($r = 0; $r < $rows; $r++) {
			for ($c = 0; $c < $cols; $c++) {
				$ord = $r * $cols + $c + 1;
				$map = '<table style="border-collapse:collapse;margin:0">';
				for ($rr = 0; $rr < $rows; $rr++) {
					$map .= '<tr>';
					for ($cc = 0; $cc < $cols; $cc++) {
						$n = $rr * $cols + $cc + 1;
						$hl = ($rr == $r && $cc == $c);
						$map .= '<td style="width:20pt;height:15pt;border:1.5pt solid #333;text-align:center;font:bold 10pt Arial;'
							. ($hl ? 'background:#2e7d32;color:#fff' : 'background:#fff;color:#333') . '">' . $n . '</td>';
					}
					$map .= '</tr>';
				}
				$map .= '</table>';
				$box = '<div style="text-align:center;white-space:nowrap">'
					. '<div style="display:inline-block;vertical-align:middle;margin-right:6pt">' . $map . '</div>'
					. '<div style="display:inline-block;vertical-align:middle;text-align:left">'
					. '<div style="font:bold 13pt Arial,sans-serif;color:#000">Sheet ' . $ord . ' of ' . $N . '</div>'
					. '<div style="font:bold 8pt Arial;color:#2e7d32;margin-top:1pt">place in number order</div>'
					. '<div style="font:7pt Arial;color:#1a4fd0;margin-top:1pt">line up the blue &#9670; &middot; dotted = trim/fold edge</div>'
					. '</div></div>';
				$bw = 240;
				$style = 'position:absolute;width:' . $bw . 'pt;left:' . round($c * ($tw - $ov) + $tw / 2 - $bw / 2, 1) . 'pt;';
				$style .= ($r == 0) ? 'top:' . $safe . 'pt;' : 'bottom:' . $safe . 'pt;';
				$labels .= '<div style="' . $style . '">' . $box . '</div>';
			}
		}

		// Join marks in each overlap strip: the strip is shared by the two sheets that
		// meet there, so the SAME mark (showing both sheet numbers) prints on both -
		// slide the sheets until the identical marks sit on top of each other, then
		// tape. Red, in the outer band, off the plan.
		// Diamond registration + trim/fold guide, at each seam:
		//  - a filled BLUE diamond centred on the seam (the middle of the shared strip,
		//    where the later sheet is folded): the later sheet is folded on the seam and
		//    laid on top, so the earlier sheet's half of the diamond meets the later
		//    sheet's half - ONE clean diamond when aligned, a broken/doubled one when
		//    off. In the top & bottom (or left & right) bands, so tilt shows too.
		//    Half-diagonal (~6.7mm with border) < half the overlap (10mm). Its outer tip
		//    is $safe (10mm) in from the outer paper edge so the printer does not cut it.
		//  - a dotted grey fold line on the same seam, on the later (on-top) sheet only.
		//    Drawn per-tile in dh_tile_pdf_to_a4() so the covered/underneath sheet is
		//    left unmarked.
		$Wc = $best['Wc']; $Hc = $best['Hc'];
		$ds = 24;                                     // filled diamond; with its 1.5pt border ~19pt half-diagonal (< 10mm = half the overlap)
		$dg = 'position:absolute;width:' . $ds . 'pt;height:' . $ds . 'pt;background:#1a4fd0;border:1.5pt solid #0a2f80;'
			. 'transform:rotate(45deg);-webkit-transform:rotate(45deg);';
		// Box edge offset from the outer edge so the diamond's outer TIP is $safe in:
		// centre = $safe + half-diagonal of the bordered box; box edge = centre - half its side.
		$dbox = $ds + 3;                              // side incl. the 1.5pt border on both sides
		$off = round($safe + $dbox * 0.7071 - $dbox / 2, 1);
		// Only the blue diamonds are drawn on the shared canvas. The dotted trim/fold
		// line is drawn per-tile in dh_tile_pdf_to_a4() - on each sheet's OWN leading
		// (top/left, on-top) edge only - so the redundant line on the underneath edge
		// of the neighbour is simply not drawn, without moving the ones that are kept.
		for ($c = 1; $c < $cols; $c++) {              // vertical seams (sheets side by side)
			$split = $c * ($tw - $ov) + $ov / 2;      // middle of the shared strip
			$dx = round($split - $dbox / 2, 1);       // centre the bordered box on the seam
			$labels .= '<div style="' . $dg . 'left:' . $dx . 'pt;top:' . $off . 'pt;"></div>';
			$labels .= '<div style="' . $dg . 'left:' . $dx . 'pt;bottom:' . $off . 'pt;"></div>';
		}
		for ($r = 1; $r < $rows; $r++) {              // horizontal seams (sheets stacked)
			$split = $r * ($th - $ov) + $ov / 2;      // middle of the shared strip
			$dy = round($split - $dbox / 2, 1);
			$labels .= '<div style="' . $dg . 'top:' . $dy . 'pt;left:' . $off . 'pt;"></div>';
			$labels .= '<div style="' . $dg . 'top:' . $dy . 'pt;right:' . $off . 'pt;"></div>';
		}
		$full = preg_replace('#</body>#i', $labels . '</body>', $full, 1);

		$canvstub = tempnam(sys_get_temp_dir(), 'DIPI-BIG');
		$canv = $canvstub . '.pdf';
		create_pdf_from_html_size($full, $canv, $best['Wc'] / 72 * 25.4, $best['Hc'] / 72 * 25.4);
		dh_tile_pdf_to_a4($canv, $tmp, $best['cols'], $best['rows'], $best['tw'], $best['th'], $ov, $best['Hc']);
		@unlink($canv);
		@unlink($canvstub);
		$name_suffix = '_' . $sheets . 'sheets';
	}

	$base = dh_course_file_basename($centre, $course, 'seating');
	$title = $base . '_' . application_filename_part($sec_label) . $name_suffix;
	$filename = $title . '.pdf';
	// Set the PDF /Title too - Chrome's inline viewer uses it for the download name
	// instead of Content-Disposition, and the tiled multi-sheet PDF has none (would
	// otherwise fall back to the course id in the URL).
	dh_pdf_set_title($tmp, $title);
	header('Content-Type: application/pdf');
	header('Content-Disposition: inline; filename="' . $filename . '"');
	header('Cache-Control: private');
	if (file_exists($tmp)) { readfile($tmp); @unlink($tmp); }
	@unlink($outstub);
	exit;
}

function dh_generate_seating_plan($centre, $course, $pdf = '', $read_only = FALSE, $return_html = FALSE)
{
	global $base_url;
	if (!is_array($course))
		$course = array($course);

	$dl_name = dh_course_file_basename($centre, $course[0], 'seating');
	$out = '<html><head><title>'.$dl_name.'</title><script src="https://code.jquery.com/jquery-1.12.4.js"></script>
  <script src="https://code.jquery.com/ui/1.12.1/jquery-ui.js"></script>
  <script src="'.$base_url.'/sites/all/modules/dh_manageapp/js/seat-store-confirm.js?v='.filemtime(drupal_get_path("module","dh_manageapp")."/js/seat-store-confirm.js").'"></script>
  <script>
  $( function() {

    //$( ".sortable-m" ).sortable({ items: "td" });
    //$( ".sortable-m" ).disableSelection();
    //$( ".sortable-f" ).sortable({ items: "td" });
    //$( ".sortable-f" ).disableSelection();
    //$(".chowky-div").sortable({ items: "td" });
    //$(".chowky-div").disableSelection();

	/* Hidden, not emptied: keeps its width so a CW/CH seat-aid badge sits right after the (background) number. */
	$(".sortable-m .seatnumber").css("visibility", "hidden");
	$(".bg-table-m .s-acco").empty();
	$(".bg-table-m .s-name").empty();
	$(".bg-table-m .s-old-student").empty();
	$(".bg-table-m .s-age").empty();
	$(".bg-table-m .s-backrest").empty();
  $(".bg-table-m .s-cell").empty();

	$(".sortable-f .seatnumber").css("visibility", "hidden");
	$(".bg-table-f .s-acco").empty();
	$(".bg-table-f .s-name").empty();
	$(".bg-table-f .s-old-student").empty();
	$(".bg-table-f .s-age").empty();
	$(".bg-table-f .s-backrest").empty();
  $(".bg-table-f .s-cell").empty();

	$(".bg-table-m .drag-img").empty();
	$(".bg-table-f .drag-img").empty();


	/* The grids are already <ul>s of floated <li> cells with their width fixed in
	   PHP (dh_render_seat_grid, cols x cell-width), so there is nothing to convert
	   from a table or width-pin here - each grid is sized on its own, so a same-
	   direction male/female pair can no longer collide. */

    /* Shorten an over-long name at a word boundary: keep as many whole leading
       words as fit, then show the first word that does not fit as just its
       initial + "." (e.g. "Abhimanyu Singh Gaikwad Deshmukh" -> "Abhimanyu
       Singh G."). Chrome has no custom text-overflow string (it would show
       "..."), hence doing it in JS. Full name stays on hover. Run after the grid
       is built so the cell width is final. */
    $(".sortable-m .s-name, .sortable-f .s-name").each(function(){
      var el = this;
      if (el.scrollWidth <= el.clientWidth) return;
      var full = el.textContent.replace(/\s+/g, " ").replace(/^ | $/g, "");
      el.title = full;
      var words = full.split(" "), kept = [];
      for (var i = 0; i < words.length; i++) {
        el.textContent = kept.concat([words[i]]).join(" ");
        if (el.scrollWidth <= el.clientWidth) { kept.push(words[i]); continue; }
        el.textContent = kept.concat([words[i].charAt(0) + "."]).join(" ");
        while (el.scrollWidth > el.clientWidth && kept.length) {
          kept.pop();
          el.textContent = kept.concat([words[i].charAt(0) + "."]).join(" ");
        }
        break;
      }
    });

    /* Room|cell (.s-acco) keeps the normal font when it fits; only a long
       combination (e.g. FF-6A [home] TAMIL) shrinks just enough to stay on one
       line, instead of wrapping to a second line and breaking the cell height. */
    $(".sortable-m .s-acco, .sortable-f .s-acco").each(function(){
      var el = this, fs = 14;
      while (el.scrollWidth > el.clientWidth && fs > 9) { fs -= 0.5; el.style.fontSize = fs + "px"; }
    });

    $(document).on("click", ".add-row", function(){
		var $div = $(this).closest(".main-div, .chowky-div");
		var $fg = $div.find("ul[class*=sortable]").first();
		var $bg = $div.find("ul[class*=bg-table]").first();
		var cols = parseInt($div.find(".s-app-id[data-cols]").first().attr("data-cols"),10) || parseInt($(this).val(),10);
		for (var i=1 ; i <= cols ; i++)
		{
		    $fg.prepend(\'<li class="ui-state-default"><div class="drag-img no-print"><img src="/sites/all/modules/dh_manageapp/imgs/drag.png" alt="drag"></div></li>\');
	    	$bg.prepend(\'<li class="ui-state-default"></li>\');
		}
		$(".sortable-m .drag-img").hide();
		$(".sortable-f .drag-img").hide();
	});

    original_array = [];

  /* Seat of every student card now: [app id, row, col, section id, section label]. */
  function dhMainSeatPos() {
    var arr = [];
    $(".ui-sortable li .s-app-id").each(function(){
      var closest_ul = $(this).closest("ul");
      var application_id = $(this).attr("data-s-app-id");
      var col_per_row = $(this).attr("data-cols");
      if(application_id)
      {
        var no_of_li = closest_ul.children("li").length;
        var current_li = $(this).closest("li").index()+1;
        var current_position = no_of_li - current_li + 1;
        var student_row = Math.ceil(current_position / col_per_row) - 1;
        var student_column = (current_position % col_per_row) - 1;
        if(student_column == -1)
          student_column = col_per_row - 1 ;
        var $sec = $(this).closest("[data-section]");
        arr.push([application_id, student_row, student_column, $sec.attr("data-section") || "", $sec.attr("data-section-label") || ""]);
      }
    });
    return arr;
  }

  /* Students whose seat changed since the page loaded (not stored yet). */
  function dhMainChanged() {
    var originalMap = {};
    original_array.forEach(function(row){ originalMap[row[0]] = row; });
    var changed = [];
    dhMainSeatPos().forEach(function(row){
      var id = row[0];
      if (!originalMap[id] || JSON.stringify(originalMap[id]) !== JSON.stringify(row.slice(0,3))) {
        changed.push(row);
      }
    });
    return changed;
  }

  /* The seat tools script asks this before a grid move reloads the page. */
  window.dhSeatPendingCount = function(){ return dhMainChanged().length; };

  $(".store-seat-changes").click( function(){
    var $btn = $(this);
    var current_path = window.location.pathname;
    var update_path = current_path.replace("seating", "seating-update");
    var changed = dhMainChanged();

    if (!changed.length) { alert("No seat changes to save."); return; }

    // Group the changed seats by section so the operator can confirm/deselect.
    var secmap = {}, seclist = [];
    changed.forEach(function(row){
      var sid = row[3] || "?", slbl = row[4] || "Section";
      if (!secmap[sid]) { secmap[sid] = { id: sid, label: slbl, count: 0 }; seclist.push(secmap[sid]); }
      secmap[sid].count++;
    });

    dhSectionSaveConfirm(seclist, function(checkedIds){
      var toSave = [];
      changed.forEach(function(row){ if (checkedIds[row[3] || "?"]) toSave.push([row[0], row[1], row[2]]); });
      if (!toSave.length) return;   // no section kept -> save nothing
      // Every Store button (top and per section) goes off, so a save cannot be sent twice.
      $(".store-seat-changes").off("click").prop("disabled", true);
      $btn.html("Processing... updated seating plan will be loaded soon.");
      $.getJSON( update_path, { u: JSON.stringify(toSave) } )
        .done(function( json ) {
          if (json.status == "OK") {
            setTimeout(function() { window.location = current_path; }, 5000);
          } else {
            alert("Update failed!\n"+json.msg);
          }
        })
        .fail(function() { alert("Update failed fail!"); });
    });
  });

	$(".sortable-m .drag-img").hide();
	$(".sortable-f .drag-img").hide();


	$(document).on("mouseenter", ".ui-state-default", function(){
			$(this).css({"cursor": "grab"});
	        $(this).find(".drag-img").show();
	});
	$(document).on("mouseleave", ".ui-state-default", function(){
	        $(this).find(".drag-img").hide();
	        $(this).css({"cursor": "default"});
	});

	$(document).on("mousedown", ".ui-state-default", function(){
			$(this).css({"cursor": "move"});
	});
	$(document).on("mouseup", ".ui-state-default", function(){
	        $(this).css({"cursor": "grab"});
	});

    // Easier drop: land where the CURSOR is (not >50% card overlap), with a
    // visible seat-sized "drop here" placeholder. Model is unchanged (reorder ->
    // recompute row/col by list index on save).
    var dhSortOpts = { tolerance: "pointer", forcePlaceholderSize: true, placeholder: "dh-seat-ph", cursorAt: { left: 40, top: 20 }, opacity: 0.85 };
    $(".sortable-m").sortable(dhSortOpts);
    $(".sortable-m").disableSelection();

    $(".sortable-f").sortable(dhSortOpts);
    $(".sortable-f").disableSelection();


    original_array = dhMainSeatPos().map(function(r){ return r.slice(0,3); });

  } );
  </script>
';

	$settings = db_query("select cs_seat_config from dh_center_setting where cs_center=$centre")->fetchField();
	$config_errors = dh_validate_seat_config($settings);
	if (!empty($config_errors))
		return dh_seat_config_error_output($centre, $config_errors, $pdf, $course);
	$alpha = db_query("select cs_seat_naming_conv from dh_center_setting where cs_center=$centre")->fetchField();
	$ini = array();
	if ($settings <> '')
		$ini = parse_ini_string($settings, true, INI_SCANNER_RAW);
	if (!isset($ini['LEFT']['gender']))
		$ini['LEFT']['gender'] = 'F';
	if (!isset($ini['RIGHT']['gender']))
		$ini['RIGHT']['gender'] = 'M';

	$out .= '<style>@import url("'.$base_url.'/sites/all/modules/dh_manageapp/css/seating.css?v='.filemtime(drupal_get_path("module","dh_manageapp")."/css/seating.css").'");</style></head><body>';
	$out .= '<div class="helptext no-print">
		<h2>Editing Seating Plan:</h2>
		<p>Male and Female each on their own page, laid out from the hall dimensions in the centre\'s Seating Configuration (the [RIGHT] / [LEFT] section keys). "Regenerate" (on the course page) re-packs all seats from the configuration; "Regenerate this section" (in each section) re-packs only that section.</p>
		<p>1- Check basic Hall Settings in <a href="/wiki-centre-settings">Center Settings</a>.</p>
		<p>2- Rearrange the plan by dragging and dropping student seats in grid.</p>
		<p>3- Create empty rows for a grid by clicking "+ Blank Row" button if needed.</p>
		<p>4- Adjust the columns of a grid: "+ Col" adds a column and re-flows the students to fill it; "&minus; Col" removes a column and re-flows; "+ Blank Col" inserts an empty column to drag students into. (Take effect after "Store Seat Changes".)</p>
    <p>5- Save Sitting arrangement changes by clicking "Store Seat Changes" button (at the top of the page, or in the bar of each section).</p>
		<p>6- Print by clicking "Print Seating Plan" button or CTL-P.</p>
		<p>7- Adjust print settings(Layout, Scale, Paper Size) as needed and print the seating plan.</p>
		<p>8- On top of each plan there are green buttons. "Print this section" makes one A4 PDF of just that plan (Male, Female or a single group). If a plan is big and looks too small on one A4, use "on 2 sheets" or "on 4 sheets": it prints the same plan bigger, split over 2 or 4 A4 papers.</p>
		<p>9- To mark a chowky or chair at a student\'s own seat: move the mouse over the student, click the small "+" next to the seat number and choose "CW - Chowky" or "CH - Chair". A small <span class="legend-aid">CW</span> or <span class="legend-aid">CH</span> mark shows next to the seat number. It is saved at once (no need to click "Store Seat Changes"), it moves with the student and it prints. To change or remove it, click the mark and choose again, or "None". This mark is different from the separate Chowky / Chair grid.</p>
		<p>10- To swap two students, or to move a student into an empty seat: in the bar of the section, click "Swap / Move seats". Click a student, then click another seat in the same grid. If that seat has a student, the two swap. If it is empty, the student moves there. Nobody else moves. Then click "Store Seat Changes". Click "Swap / Move seats" again to go back to drag and drop.</p>
		<p>11- Backrest: move the mouse over a student in the main grid, click the small "&#8942;" button and choose "Add backrest" or "Remove backrest". It is saved at once.</p>
		<p>12- To move a student between the main grid and the Chowky / Chair grid: click the small "&#8942;" button and choose "Move to chowky grid" (Chowky or Chair) or "Move to main grid" (with or without backrest). It is saved at once and the page reloads, so first store your seat changes. The student goes to a new row at the top of the other grid. Then use "Swap / Move seats" to put them in the right seat.</p>
		<p>13- To make only one section again (for example only Female, or only Group 1 - Male): click the red "Regenerate this section" button in the bar of that section. Only that section is made again from the Seating Configuration, in seniority order; the other sections stay as they are. First store your other seat changes. To make the whole plan again, use "Regenerate" on the course page.</p>
        <h3>Joining the 2-Page or 4-Page Seating Plan</h3>

        <p><strong>Step 1:</strong> If a dotted line is present, fold the printed page along the dotted line so that the strip outside the line folds behind the page. That strip is printed again on the other page, so nothing is lost.</p>

        <p><strong>Step 2:</strong> Join the pages using clear tape on both the front and back. Align the printed diamond marks carefully while joining the pages.</p>

        <ul>
          <li>For a <strong>2-page seating plan</strong>, join in this order: <strong>Page 1 → Page 2</strong></li>
          <li>For a <strong>4-page seating plan</strong>, join in this order: <strong>Page 1 → Page 2 → Page 3 → Page 4</strong></li>
        </ul>
		<p>Note: All help text and buttons will be ignored on print.</p>
		</div>
		<a class="no-print" href="'.$base_url.'/course/'.$centre.'/'.(is_array($course)?$course[0]:$course).'" style="margin-right:10px">&#8592; Back to Course page</a>
		<button class="no-print" onclick="window.print()">Print Seating Plan</button>
    <button type="button" class="no-print store-seat-changes">Store Seat Changes</button>'.dh_seat_regen_notice('all');
	if ( is_array($course) )
	{
		$course_name = '';
		$h = db_query("select c_name from dh_course where c_id in (".implode(",", $course).")");
		while($r = $h->fetchAssoc())
			$course_name .= $r['c_name']." / ";
	}

	$q = "select a_id, aa_id, a_gender, a_old,  CONCAT_WS(' ', NULLIF(TRIM(a_f_name),''), NULLIF(TRIM(a_m_name),''), NULLIF(TRIM(a_l_name),'')) as 'Full Name', TIMESTAMPDIFF( YEAR, a_dob, CURDATE() ) as 'Age', ac_teen, ac_10d, ac_stp, ac_spl, ac_20d, ac_30d, ac_45d, ac_60d, ac_tsc, ac_teacher, aa_cell, aa_group, aa_acco, aa_section, aa_laundry, aa_valuable, aa_chowky, aa_chair, aa_backrest, aa_seat_aid, aa_seat_row, aa_seat_col from dh_applicant left join dh_applicant_course on a_id=ac_applicant left join dh_applicant_attended on a_id=aa_applicant  left join dh_teacher t on ( ac_teacher_code = CONCAT(t_code,'-',t_gender )) where a_course in (".implode(",", $course).") and a_attended=1 and a_type='Student' ".dh_view_gender_sql()." order by  a_gender, IFNULL(ac_teacher,0) desc, IFNULL(t_seniority,0) desc, IFNULL(t_year_appointed,".date("Y").") , IFNULL(ac_60d,0) desc, IFNULL(ac_45d,0) desc, IFNULL(ac_30d,0) desc, IFNULL(ac_20d,0) desc, IFNULL(ac_tsc,0) desc, IFNULL(ac_spl,0) desc, IFNULL(ac_stp,0) desc, IFNULL(ac_10d,0) desc, IFNULL(ac_teen,0) desc, IFNULL(ac_service,0) desc, TIMESTAMPDIFF( YEAR, a_dob, CURDATE() ) desc";
	$result = db_query($q);
	$seats['chowky'] = $seats['seats'] = array();
	$max_col_chowky['M'] = 0; $max_col_chowky['F'] = 0; $max_col['M'] = 0; $max_col['F'] = 0;
	$counter = array();
	while($r = $result->fetchAssoc())
	{
		if ($r['aa_chowky'] || $r['aa_chair'])
		{
			if ( $r['aa_seat_col'] > $max_col_chowky[strtoupper($r['a_gender'])] )
				$max_col_chowky[strtoupper($r['a_gender'])] = $r['aa_seat_col'];
			if (!isset($counter[strtoupper($r['a_gender'])."-ch"]))
				$counter[strtoupper($r['a_gender'])."-ch"] = 1;
			$r['counter'] = $counter[strtoupper($r['a_gender'])."-ch"];
			$counter[strtoupper($r['a_gender'])."-ch"]++;
			$seats[strtoupper($r['a_gender'])]['chowky'][$r['aa_seat_row']][$r['aa_seat_col']] = $r;			
		}
		else
		{
			if ( $r['aa_seat_col'] > $max_col[strtoupper($r['a_gender'])] )
				$max_col[strtoupper($r['a_gender'])] = $r['aa_seat_col'];
			if (!isset($counter[strtoupper($r['a_gender'])."-seat"]))
				$counter[strtoupper($r['a_gender'])."-seat"] = 1;
			$r['counter'] = $counter[strtoupper($r['a_gender'])."-seat"];
			$counter[strtoupper($r['a_gender'])."-seat"]++;
			$seats[strtoupper($r['a_gender'])]['seats'][$r['aa_seat_row']][$r['aa_seat_col']] = $r;			
		}
	}

	$place = 'RIGHT';

	if ($ini['RIGHT']['gender'] == 'M')
		$male_dir = LEFT_TO_RIGHT;
	else
		$male_dir = RIGHT_TO_LEFT;
	$male_section = ($ini['RIGHT']['gender'] == 'M') ? 'RIGHT' : 'LEFT';
	$male_dir = dh_seat_direction(isset($ini[$male_section]['SeatDirection']) ? $ini[$male_section]['SeatDirection'] : '', $male_dir);
	$male_chowky_pos = dh_chowky_position(isset($ini[$male_section]['ChowkyPosition']) ? $ini[$male_section]['ChowkyPosition'] : '', $male_dir);

	// Read-only surface (AT view): never persist seat labels or enable drag.
	// Editing tools (CW/CH mark, student menu, section buttons) only on the live
	// editable page: never in the AT view, a PDF or returned HTML.
	$edit_tools = (!$read_only && $pdf == '' && !$return_html);
	$mopts = array('write_seat' => !$read_only, 'drag' => !$read_only,
		'seat_aid_edit' => $edit_tools, 'special_edit' => $edit_tools);
	// Each grid's later label start for this course (inc/seat-label-start.inc); 0 = normal.
	$label_starts = dh_seat_label_starts($course[0], 'main');
	$label_block = $edit_tools ? dh_seat_label_start_blocker($course[0]) : '';
	// A side scope (AT view) shows only that side's section.
	if (dh_view_gender_on('M'))
	{
	$out .= '<div class="dh-page-sep no-print"></div>';   // screen-only gap before the male page
	$out .= '<div class="seat-section" id="'.dh_seat_sec_anchor('M').'" data-section="M" data-section-label="Male">';
	$out .= dh_seat_plan_header('Seating Plan - MALE<br>'.$course_name);
	$out .= '<div class="dh-print-bar no-print">'
		. l('&#128424; Print this section', 'seating-section-pdf/'.$centre.'/'.$course[0], array('html' => TRUE, 'query' => array('sec' => 'M', 'plan' => 'main'), 'attributes' => array('class' => array('dh-print-section'), 'target' => '_blank', 'title' => 'Print only this section as a page-filling A4 PDF')))
		. ' ' . l('&#128424; on 2 sheets', 'seating-section-pdf/'.$centre.'/'.$course[0], array('html' => TRUE, 'query' => array('sec' => 'M', 'plan' => 'main', 'sheets' => 2), 'attributes' => array('class' => array('dh-print-section'), 'target' => '_blank', 'title' => 'Print this section bigger, split across 2 A4 sheets to tape together')))
		. ' ' . l('&#128424; on 4 sheets', 'seating-section-pdf/'.$centre.'/'.$course[0], array('html' => TRUE, 'query' => array('sec' => 'M', 'plan' => 'main', 'sheets' => 4), 'attributes' => array('class' => array('dh-print-section'), 'target' => '_blank', 'title' => 'Print this section bigger, split across 4 A4 sheets to tape together')))
		. ($edit_tools ? dh_seat_section_tools_html().dh_seat_regen_link('main', $centre, $course[0], 'M', 'Male').dh_seat_label_start_button('main', 'M', 'Male', $alpha, $label_starts, $label_block).dh_seat_regen_notice('M') : '')
		. '</div>';
	if ($edit_tools)
		$out .= dh_seat_tools_js($centre, $course[0]);
	if ($edit_tools)
		$out .= dh_seat_label_start_js($centre, $course[0], $alpha);
	if ($mopts['seat_aid_edit'])
		$out .= dh_seat_aid_js($centre, $course[0]);
	$out_seats = dh_render_seat_grid($seats['M']['seats'], $max_col['M']+1, null, $male_dir, 'main-div', $alpha, $mopts + array('label_start' => dh_seat_label_start_of($label_starts, 'M', 'main')), 'M', 'Male');
	$out_chowky = dh_render_seat_grid($seats['M']['chowky'], $max_col_chowky['M']+1, null, $male_dir, 'chowky-div', $alpha, $mopts + array('label_start' => dh_seat_label_start_of($label_starts, 'M', 'chowky')), 'M', 'Male');
	$out .= dh_layout_seats_chowky($out_seats, $out_chowky, $male_chowky_pos);

	$out .= '<div class="teacher-seat">TEACHER</div>';
	$out .= '</div>';   // .seat-section (Male)
	$out .= '<div class="footer"></div>';
	}

	if ($ini['LEFT']['gender'] == 'F')
		$female_dir = RIGHT_TO_LEFT;
	else
		$female_dir = LEFT_TO_RIGHT;
	$female_section = ($ini['LEFT']['gender'] == 'F') ? 'LEFT' : 'RIGHT';
	$female_dir = dh_seat_direction(isset($ini[$female_section]['SeatDirection']) ? $ini[$female_section]['SeatDirection'] : '', $female_dir);
	$female_chowky_pos = dh_chowky_position(isset($ini[$female_section]['ChowkyPosition']) ? $ini[$female_section]['ChowkyPosition'] : '', $female_dir);

	$place = 'LEFT';

	if (dh_view_gender_on('F'))
	{
	$out .= '<div class="dh-page-sep no-print"></div>';   // screen-only gap before the female page
	$out .= '<div class="seat-section" id="'.dh_seat_sec_anchor('F').'" data-section="F" data-section-label="Female">';
	$out .= dh_seat_plan_header('Seating Plan - FEMALE<br>'.$course_name);
	$out .= '<div class="dh-print-bar no-print">'
		. l('&#128424; Print this section', 'seating-section-pdf/'.$centre.'/'.$course[0], array('html' => TRUE, 'query' => array('sec' => 'F', 'plan' => 'main'), 'attributes' => array('class' => array('dh-print-section'), 'target' => '_blank', 'title' => 'Print only this section as a page-filling A4 PDF')))
		. ' ' . l('&#128424; on 2 sheets', 'seating-section-pdf/'.$centre.'/'.$course[0], array('html' => TRUE, 'query' => array('sec' => 'F', 'plan' => 'main', 'sheets' => 2), 'attributes' => array('class' => array('dh-print-section'), 'target' => '_blank', 'title' => 'Print this section bigger, split across 2 A4 sheets to tape together')))
		. ' ' . l('&#128424; on 4 sheets', 'seating-section-pdf/'.$centre.'/'.$course[0], array('html' => TRUE, 'query' => array('sec' => 'F', 'plan' => 'main', 'sheets' => 4), 'attributes' => array('class' => array('dh-print-section'), 'target' => '_blank', 'title' => 'Print this section bigger, split across 4 A4 sheets to tape together')))
		. ($edit_tools ? dh_seat_section_tools_html().dh_seat_regen_link('main', $centre, $course[0], 'F', 'Female').dh_seat_label_start_button('main', 'F', 'Female', $alpha, $label_starts, $label_block).dh_seat_regen_notice('F') : '')
		. '</div>';
	if ($edit_tools)
		$out .= dh_seat_tools_js($centre, $course[0]);
	if ($edit_tools)
		$out .= dh_seat_label_start_js($centre, $course[0], $alpha);
	$out_chowky = dh_render_seat_grid($seats['F']['chowky'], $max_col_chowky['F']+1, null, $female_dir, 'chowky-div', $alpha, $mopts + array('label_start' => dh_seat_label_start_of($label_starts, 'F', 'chowky')), 'F', 'Female');
	$out_seats = dh_render_seat_grid($seats['F']['seats'], $max_col['F']+1, null, $female_dir, 'main-div', $alpha, $mopts + array('label_start' => dh_seat_label_start_of($label_starts, 'F', 'main')), 'F', 'Female');
	$out .= dh_layout_seats_chowky($out_seats, $out_chowky, $female_chowky_pos);

	$out .= '<div class="teacher-seat">TEACHER</div>';
	$out .= '</div>';   // .seat-section (Female)
	$out .= '<div class="footer"></div>';
	}

	$out .= '<script>
(function($){
  var DH_CONV = '.(int)$alpha.';
  function dhLetter(n){ n=parseInt(n,10); var s=""; do{ s=String.fromCharCode(65+(n%26))+s; n=Math.floor(n/26)-1; }while(n>=0); return s; }
  function dhLabel(col,row,st){ st=st||0; return (DH_CONV==2) ? (dhLetter(row)+(col+1+st)) : (dhLetter(col+st)+(row+1)); }
  function dhCellW($ul){ var li=$ul.children("li")[0]; return li ? li.getBoundingClientRect().width : 142; }
  function dhUls($div){ return { fg: $div.find("ul[class*=sortable]").first(), bg: $div.find("ul[class*=bg-table]").first() }; }
  function dhCurCols($div){ var v=$div.find(".s-app-id[data-cols]").first().attr("data-cols"); if(v) return parseInt(v,10); return parseInt($div.find(".add-row").first().val(),10)||1; }
  function dhBgCell(label,pfx){ var p=pfx?("<span class=\"cwch\">"+pfx+"</span>"):""; return "<li class=\"ui-state-default\"><div class=\"s-seat-no\"><div class=\"seat-no\">"+p+"<span class=\"seatnumber\">"+label+"</span></div></div></li>"; }
  function dhRelabelBg($bg,total,cols,pfx,st){ var newR=Math.ceil(total/cols), html=""; for(var i=0;i<total;i++){ var rft=Math.floor(i/cols), cir=i%cols, sc=(cols-1)-cir, sr=(newR-1)-rft; html+=dhBgCell((DH_CONV==0) ? String(sr*cols+sc+1+(st||0)) : dhLabel(sc,sr,st),pfx); } $bg[0].innerHTML=html; }
  function dhRefreshSortable($fg){ if($fg.hasClass("ui-sortable")){ try{ $fg.sortable("refresh"); }catch(e){} } if(window.dhAidSync) window.dhAidSync(); }
  function dhReflow($div,newC){
    if(newC<1) return;
    var u=dhUls($div); if(!u.fg.length) return; var pfx=u.fg.find(".cwch").first().text();  /* chowky/chair prefix, so reflowed bg numbers keep their alignment */
    var cw=dhCellW(u.fg);
    var apps=u.fg.children("li").filter(function(){ var a=this.querySelector(".s-app-id"); return a && a.getAttribute("data-s-app-id"); }).get();
    var A=apps.length; if(!A) return;
    var newR=Math.ceil(A/newC), total=newR*newC, numEmpty=total-A;
    apps.forEach(function(el){ if(el.parentNode) el.parentNode.removeChild(el); });
    var frag=""; for(var e=0;e<numEmpty;e++) frag+="<li class=\"ui-state-default\"></li>"; u.fg[0].innerHTML=frag;
    apps.forEach(function(el){ u.fg[0].appendChild(el); });
    u.fg.find(".s-app-id").attr("data-cols",newC);
    u.fg.css("width",(newC*(cw+1))+"px");
    dhRelabelBg(u.bg,total,newC,pfx,parseInt($div.attr("data-label-start")||"0",10)); u.bg.css("width",(newC*(cw+1))+"px");
    dhRefreshSortable(u.fg);
  }
  function dhBlankCol($div){
    var u=dhUls($div); if(!u.fg.length) return; var pfx=u.fg.find(".cwch").first().text();  /* chowky/chair prefix, so reflowed bg numbers keep their alignment */
    var C=dhCurCols($div), newC=C+1, cw=dhCellW(u.fg);
    var cells=u.fg.children("li").get(); u.fg[0].innerHTML="";
    for(var i=0;i<cells.length;i++){ if(i%C===0) u.fg.append("<li class=\"ui-state-default\"></li>"); u.fg[0].appendChild(cells[i]); }
    var total=u.fg.children("li").length;
    u.fg.find(".s-app-id").attr("data-cols",newC);
    u.fg.css("width",(newC*(cw+1))+"px");
    dhRelabelBg(u.bg,total,newC,pfx,parseInt($div.attr("data-label-start")||"0",10)); u.bg.css("width",(newC*(cw+1))+"px");
    dhRefreshSortable(u.fg);
  }
  $(document).on("click",".dh-add-col",function(){ var $d=$(this).closest(".main-div,.chowky-div"); dhReflow($d,dhCurCols($d)+1); });
  $(document).on("click",".dh-del-col",function(){ var $d=$(this).closest(".main-div,.chowky-div"); var C=dhCurCols($d); if(C>1) dhReflow($d,C-1); });
  $(document).on("click",".dh-blank-col",function(){ dhBlankCol($(this).closest(".main-div,.chowky-div")); });
})(jQuery);
</script>';

	$out .= '</body></html>';

	if ($return_html)
		return $out;

	if ($pdf <> '')
		create_pdf_from_html($out, $pdf);
	else
	{
		print $out;
		exit;
	}


}

/**
 * Parse an EmptySeats / EmptyChowky list ("r-c, r-c") out of a config-section
 * array into a set of disabled grid positions keyed "row-col" (0-based, in the
 * allocator's own coordinates) that the seat allocators leave empty.
 *
 * The editor stores each gap as (row-from-front, cn) where cn is the direction-
 * aware seat number it showed. The mapping to the grid's data column (aa_seat_col)
 * is simply aa_col = cn - 1 in BOTH directions: the editor's direction-aware
 * numbering and the plan's float (sortable-m floats right and reverses the visual
 * column order; sortable-f floats left) cancel out, so the gap always lands on the
 * exact cell the operator clicked. aa_row = r - 1 (front row = bottom). $direction
 * is kept for clarity/future use but is not needed for the column. Only populated
 * when the config actually has empty seats, so plans without any are unaffected.
 */
function dh_empty_seat_set($section, $key, $cols, $direction)
{
	$set = array();
	$cols = (int)$cols;
	if (!is_array($section) || $cols < 1)
		return $set;
	$val = '';
	foreach ($section as $k => $v)
		if (strcasecmp($k, $key) === 0) { $val = (string)$v; break; }
	if (trim($val) === '')
		return $set;
	foreach (explode(',', $val) as $pair)
	{
		if (!preg_match('/^\s*([0-9]+)\s*-\s*([0-9]+)\s*$/', $pair, $m))
			continue;
		$r = (int)$m[1]; $cn = (int)$m[2];
		if ($r < 1 || $cn < 1 || $cn > $cols)
			continue;
		$col = $cn - 1;
		$set[($r - 1).'-'.$col] = true;
	}
	return $set;
}


// $only_gender 'M' / 'F': re-pack only that gender's section (its main and chowky
// grids); '' re-packs both.
function dh_auto_allocate_seats($centre, $course, $only_gender = '')
{
	if (!is_array($course))
		$course = array($course);
	$settings = db_query("select cs_seat_config from dh_center_setting where cs_center=$centre")->fetchAssoc();
	if (dh_validate_seat_config($settings['cs_seat_config']))
		return;   // invalid config - dh_generate_seating_plan will show the error

	$ini = array();
	if ($settings['cs_seat_config'] <> '')
		$ini = parse_ini_string($settings['cs_seat_config'], true, INI_SCANNER_RAW);
	
	$places = array('LEFT', 'RIGHT');
	$types = array('SeatsPerRow', 'SeatsPerRowChowky');
	$special_rows['seats']['LEFT'] = $special_rows['seats']['RIGHT'] = $special_rows['chowky']['LEFT'] = $special_rows['chowky']['RIGHT'] = array();
	$seat_alloc = array();
	foreach ($types as $t) 
	{
		$seat_alloc[$t]['LEFT'] = $ini['LEFT'][$t];
		$seat_alloc[$t]['RIGHT'] = $ini['RIGHT'][$t];;
	}
	$max_col['LEFT'] = $seat_alloc['SeatsPerRow']['LEFT'];
	$max_col['RIGHT'] = $seat_alloc['SeatsPerRow']['RIGHT'];
	$max_col_chowky['LEFT'] = $seat_alloc['SeatsPerRowChowky']['LEFT'];
	$max_col_chowky['RIGHT'] = $seat_alloc['SeatsPerRowChowky']['RIGHT'];
	foreach($places as $p)
	{
		foreach($ini[$p] as $k => $v)
		{
			if (substr(strtolower($k),0,4) == 'row-' )
			{
				$special_rows['seats'][$p][str_replace("row-", "", strtolower($k)) - 1] = $v;
				if ($v > $max_col[$p])
					$max_col[$p] = $v;
			}
			elseif (substr(strtolower($k),0,4) == 'chowkyrow-' )
			{
				$special_rows['chowky'][$p][str_replace("chowkyrow-", "", strtolower($k)) - 1] = $v;
				if ($v > $max_col[$p])
					$max_col[$p] = $v;
			}	

		}		
		if (!isset($ini[$p]['gender']))
			$ini[$p]['gender'] = ($p == 'RIGHT')?'M':'F';
	}


	$q = "select a_id, aa_id, a_gender, a_old,  CONCAT_WS(' ', NULLIF(TRIM(a_f_name),''), NULLIF(TRIM(a_m_name),''), NULLIF(TRIM(a_l_name),'')) as 'Full Name', TIMESTAMPDIFF( YEAR, a_dob, CURDATE() ) as 'Age', ac_teen, ac_10d, ac_stp, ac_spl, ac_20d, ac_30d, ac_45d, ac_60d, ac_tsc, ac_teacher, aa_group, aa_acco, aa_section, aa_laundry, aa_chowky, aa_valuable, aa_chowky, aa_chair, aa_backrest, a_occupation, a_education, a_langs, aa_comment, aa_cell from dh_applicant left join dh_applicant_course on a_id=ac_applicant left join dh_applicant_attended on a_id=aa_applicant left join dh_teacher t on ( ac_teacher_code = CONCAT(t_code,'-',t_gender )) where a_course IN (".implode("," , $course).") and a_attended=1 and a_type='Student' order by  a_gender, IFNULL(ac_teacher,0) desc, IFNULL(t_seniority,0) desc, IFNULL(t_year_appointed,".date("Y").") , IFNULL(ac_60d,0) desc, IFNULL(ac_45d,0) desc, IFNULL(ac_30d,0) desc, IFNULL(ac_20d,0) desc, IFNULL(ac_tsc,0) desc, IFNULL(ac_spl,0) desc, IFNULL(ac_stp,0) desc, IFNULL(ac_10d,0) desc, IFNULL(ac_teen,0) desc, IFNULL(ac_service,0) desc, TIMESTAMPDIFF( YEAR, a_dob, CURDATE() ) desc";
	$result = db_query($q);
	$data = array();
	while($r = $result->fetchAssoc())
	{
		if ($r['aa_chowky'] || $r['aa_chair'])
			$chowky[strtoupper($r['a_gender'])][$r['a_old']?'old':'new'][] = $r;
		else
			$data[strtoupper($r['a_gender'])][$r['a_old']?'old':'new'][] = $r;
	}
	if (!is_array($chowky['M']))
	{
		$chowky['M']['old'] = array();
		$chowky['M']['new'] = array();				
	}

	if (!is_array($chowky['F']))
	{
		$chowky['F']['old'] = array();
		$chowky['F']['new'] = array();		
	}

	// Empty-seat sets per side/type, using the same direction the plan renders with
	// (natural side, overridden by SeatDirection) so a gap lands on the clicked cell.
	$place = 'RIGHT';
	if ($only_gender === '' || strtoupper($ini[$place]['gender']) == $only_gender)
	{
	$sdir = dh_seat_direction(isset($ini[$place]['SeatDirection']) ? $ini[$place]['SeatDirection'] : '', LEFT_TO_RIGHT);
	$dis_s = dh_empty_seat_set($ini[$place], 'EmptySeats',  $seat_alloc['SeatsPerRow'][$place],       $sdir);
	$dis_c = dh_empty_seat_set($ini[$place], 'EmptyChowky', $seat_alloc['SeatsPerRowChowky'][$place], $sdir);
	$seats['seats'] = dh_allocate_seats($data[$ini[$place]['gender']], $seat_alloc['SeatsPerRow'][$place], $special_rows['seats'][$place], $dis_s );
	$seats['chowky'] = dh_allocate_seats($chowky[$ini[$place]['gender']], $seat_alloc['SeatsPerRowChowky'][$place], $special_rows['chowky'][$place], $dis_c );
	}

	$place = 'LEFT';
	if ($only_gender === '' || strtoupper($ini[$place]['gender']) == $only_gender)
	{
	$sdir = dh_seat_direction(isset($ini[$place]['SeatDirection']) ? $ini[$place]['SeatDirection'] : '', RIGHT_TO_LEFT);
	$dis_s = dh_empty_seat_set($ini[$place], 'EmptySeats',  $seat_alloc['SeatsPerRow'][$place],       $sdir);
	$dis_c = dh_empty_seat_set($ini[$place], 'EmptyChowky', $seat_alloc['SeatsPerRowChowky'][$place], $sdir);
	$seats['seats'] = dh_allocate_seats($data[$ini[$place]['gender']], $seat_alloc['SeatsPerRow'][$place], $special_rows['seats'][$place], $dis_s );
	$seats['chowky'] = dh_allocate_seats($chowky[$ini[$place]['gender']], $seat_alloc['SeatsPerRowChowky'][$place], $special_rows['chowky'][$place], $dis_c );
	}

	return $seats;
} 


function dh_allocate_seats($data, $cushion_cols, $special_rows = array(), $disabled = array())
{
	if (!isset($data['new']))
		$data['new'] = array();
	if (!isset($data['old']))
		$data['old'] = array();
	$seats = array();
	$row = 0; $col = 0;
	$total_cushion_seats = count($data['new']) + count($data['old']);
	// Disabled (left-empty) cells consume grid slots without holding a student, so
	// size the grid for students + gaps; the gaps are simply never filled.
	$total_for_rows = $total_cushion_seats + count($disabled);
	$i = 0; $r = 0; $total_rows = 0;
	$max_col = $cushion_cols;
	while( $i < $total_for_rows )
	{

		if (isset($special_rows[$r]))
		{
			$i += $special_rows[$r];
			if ($special_rows[$r] > $max_col)
				$max_col = $special_rows[$r];
		}
		else
			$i += $cushion_cols;
		$r++;
		$total_rows++;
	}
	$top_row = $total_rows;
	$extra = $i - $total_for_rows;
	if (isset($special_rows[$total_rows]))
		$top_col = $special_rows[$total_rows] - $extra;
	else
		$top_col = $cushion_cols - $extra;
	//$total_rows = floor($total_cushion_seats / $cushion_cols);
	$counter = 1 ;
	$alpha = db_query("select cs_seat_naming_conv from dh_center_setting where cs_center=".arg(1))->fetchField();

	foreach ($data['old'] as $r)
	{
		// Step over any disabled cell so the old student lands in the next real seat.
		if (!empty($disabled))
			while (true)
			{
				$ccols = isset($special_rows[$row]) ? $special_rows[$row] : $cushion_cols;
				if ($col >= $ccols) { $row++; $col = 0; continue; }
				if (isset($disabled[$row.'-'.$col])) { $col++; continue; }
				break;
			}
		db_update("dh_applicant_attended")->fields(array('aa_seat_col' => $col, 'aa_seat_row' => $row))->condition('aa_id', $r['aa_id'])->execute();
		$seats[$row][$col++] = $r;//$counter++;
		//$q = "update dh_applicant_attended set where "
		$current_row_cols =  $cushion_cols;
		if (isset($special_rows[$row]))
			$current_row_cols =  $special_rows[$row];
		if ($col >= $current_row_cols)
		{
			$row++;
			$col = 0;
		}
	}

		//	print "Max cols - $max_col, Total rows = $total_rows";
		// New students fill column by column into the free, non-disabled cells.
		// Index-based (not each()) so it always stops exactly when students run out.
		$new_list = array_values($data['new']);
		$new_n = count($new_list); $new_idx = 0;
		for($c=0; $c< $max_col && $new_idx < $new_n; $c++)
		{
			for($r=0; $r < $total_rows && $new_idx < $new_n; $r++ )
			{
				$current_row_cols =  $cushion_cols;
				if (isset($special_rows[$r]))
					$current_row_cols =  $special_rows[$r];
				if ( $c >= $current_row_cols )
					continue;
				if ( isset($seats[$r][$c]) && is_array($seats[$r][$c]) )
					continue;
				if ( isset($disabled[$r.'-'.$c]) )
					continue;
				if ($r == ($total_rows-1))
					if ($c >= $top_col)
						continue;
				$seat_data = $new_list[$new_idx++];
				db_update("dh_applicant_attended")->fields(array('aa_seat_col' => $c, 'aa_seat_row' => $r))->condition('aa_id', $seat_data['aa_id'])->execute();
				$seats[$r][$c] = $seat_data;
			}
		}


	return $seats;
}

/**
 * Render ONE seating grid - a "section": one gender's main hall, or one group's
 * grid. Shared by the main plan and the group plan so both stay in lockstep.
 *
 * Emits the two-layer markup: a fixed background <ul class="bg-table-*"> (holds the
 * seat numbers) behind a draggable foreground <ul class="sortable-*"> (holds the
 * student cards); the layers are separated in the page's on-load script. The grid
 * WIDTH is fixed here in PHP (cols x cell width), so every grid is sized on its own
 * and no on-load JS width-pinning is needed (that class-based pinning is exactly
 * what let a same-direction male/female pair collide).
 *
 * @param $seats        [row][col] => applicant row; col is the DATA column, reversed
 *                      at render (col2) so aa_seat_col 0 prints on the direction side.
 * @param $cushion_cols grid width in columns.
 * @param $max_row      highest row index, or NULL to derive it from $seats.
 * @param $direction    LEFT_TO_RIGHT (-m, floats right) or RIGHT_TO_LEFT (-f, left).
 * @param $div          wrapper class ('main-div' / 'chowky-div').
 * @param $alpha        cs_seat_naming_conv (0 = numeric counter, else lettered).
 * @param $opts         ['write_seat'=>bool persist aa_seat (main plan only),
 *                       'drag'=>bool show the drag handle (main plan only)].
 */
function dh_render_seat_grid($seats, $cushion_cols, $max_row, $direction, $div, $alpha, $opts = array(), $section = '', $section_label = '')
{
	if (count((array)$seats) <= 0)
		return '';
	if ($max_row === null)
		$max_row = max(array_keys($seats));
	$rows = $max_row + 1;
	$write_seat = !empty($opts['write_seat']);
	// Which column the computed label is cached into: aa_seat (main plan) or
	// aa_group_seat (group plan). Whitelisted - it goes into SQL.
	$write_col  = (!empty($opts['write_col']) && in_array($opts['write_col'], array('aa_seat', 'aa_group_seat'), true)) ? $opts['write_col'] : 'aa_seat';
	$drag       = !empty($opts['drag']);

	// The grid's later label start (inc/seat-label-start.inc): letters or column
	// numbers move by $start; the numbered counter begins $start higher. 0 = normal.
	$start = isset($opts['label_start']) ? max(0, (int) $opts['label_start']) : 0;
	$counter = $rows * $cushion_cols + $start;
	$cls    = ($direction == LEFT_TO_RIGHT) ? 'sortable-m' : 'sortable-f';
	$bg_cls = ($direction == LEFT_TO_RIGHT) ? 'bg-table-m' : 'bg-table-f';
	$width  = ($cushion_cols * 142) + 6;

	$ret = '<div class="'.$div.'"'.($section !== '' ? ' data-section="'.check_plain($section).'" data-section-label="'.check_plain($section_label).'"' : '')
		.($start ? ' data-label-start="'.$start.'"' : '').'>';
	$out = '<ul class="'.$cls.'" style="width:'.$width.'px">';

	for ($row = $rows - 1; $row >= 0; $row--)
	{
		for ($col = 0; $col < $cushion_cols; $col++)
		{
			$col2 = $cushion_cols - $col - 1;
			$s_no_val = $alpha ? dh_seat_label($col2, $row, $alpha, $start) : $counter;
			$counter--;
			$s_no_html = '<span class="seatnumber">'.$s_no_val.'</span>';
			$seat_no = '<div class="seat-no">'.$s_no_html.'</div>';

			$out .= '<li class="ui-state-default">';
			if ($drag)
				$out .= '<div class="drag-img no-print"><img src="/sites/all/modules/dh_manageapp/imgs/drag.png" alt="drag"></div>';

			if ( isset($seats[$row][$col2]) && is_array($seats[$row][$col2]) )
			{
				$r = $seats[$row][$col2];
				if ($r['aa_chowky']) $seat_no = '<div class="seat-no"><span class="cwch">CW-</span>'.$s_no_html.'</div>';
				if ($r['aa_chair'])  $seat_no = '<div class="seat-no"><span class="cwch">CH-</span>'.$s_no_html.'</div>';

				if ($write_seat)
				{
					$aa_seat = $s_no_val;
					if ($r['aa_chowky']) $aa_seat = 'CW-'.$aa_seat;
					if ($r['aa_chair'])  $aa_seat = 'CH-'.$aa_seat;
					db_query("update dh_applicant_attended aa left join dh_applicant a on a.a_id = aa.aa_applicant set `$write_col`=:aa_seat where a_id=:a_id",
						array(":aa_seat" => $aa_seat, ":a_id" => $r['a_id']));
				}

				// Seat aid at a main/group-grid seat (not the chowky grid): CW = chowky,
				// CH = chair. Display only - the allocators never read aa_seat_aid.
				$aid = ($div == 'main-div' && isset($r['aa_seat_aid']) && in_array($r['aa_seat_aid'], array('CW', 'CH'), true)) ? $r['aa_seat_aid'] : '';
				$aid_html = '';
				if ($div == 'main-div' && !empty($opts['seat_aid_edit']))
					$aid_html = ($aid !== '')
						? '<button type="button" class="s-aid s-aid-btn" data-aid="'.$aid.'" title="Chowky / chair at this seat">'.$aid.'</button>'
						: '<button type="button" class="s-aid-btn s-aid-add no-print" data-aid="" title="Mark chowky / chair at this seat">+</button>';
				elseif ($aid !== '')
					$aid_html = '<span class="s-aid">'.$aid.'</span>';

				// Student menu (backrest, move to the other grid) for js/seat-tools.js.
				// Only on an editable plan page: never in print, PDFs or the AT view.
				$sp_attr = $sp_html = '';
				if (!empty($opts['special_edit']))
				{
					$sp = $r['aa_chowky'] ? 'chowky' : ($r['aa_chair'] ? 'chair' : ($r['aa_backrest'] ? 'backrest' : 'none'));
					$sp_attr = ' data-special="'.$sp.'"';
					$sp_html = '<button type="button" class="s-special-btn no-print" title="Backrest / move to the other grid">&#8942;</button>';
				}

				$t = $r['a_old'] ? '(O)' : '';
				$teacher = '';
				$br = ($r['aa_backrest'] || $r['aa_chowky']) ? 's-backrest-yes' : '';
				$short_courses = $long_courses = '';
				if ($r['a_old'])
				{
					$short_courses = 's:'.($r['ac_teen'] + $r['ac_10d'] + $r['ac_stp']);
					$long_courses  = 'L:'.($r['ac_20d'] + $r['ac_30d'] + $r['ac_45d'] + $r['ac_60d'] + $r['ac_tsc'] + $r['ac_spl']);
					if ($r['ac_teacher']) $teacher = 's-teacher';
				}
				$out .= '<div class="s-app-id" data-s-app-id="'.$r['a_id'].'" data-cols="'.$cushion_cols.'"'.$sp_attr.'></div>'.
					'<div class="s-seat-no">'.str_replace($s_no_html.'</div>', $s_no_html.$aid_html.$sp_html.'</div>', $seat_no).'</div>'.
					'<div class="s-acco">'.$r['aa_section'].'-'.$r['aa_acco'].($r['aa_cell'] ? dh_room_cell_sep().$r['aa_cell'] : '').'</div>'.
					'<div class="s-cell"></div>'.
					'<div class="s-name '.$teacher.'">'.$r['Full Name'].'</div>'.
					'<div class="s-old-student">'.$t.' '.$short_courses.'&nbsp;'.$long_courses.'</div>'.
					'<div class="s-age">'.(($r['Age'] !== null && $r['Age'] !== '') ? $r['Age'].'y' : '').'</div>'.
					'<div class="s-backrest '.$br.'"></div>';
			}
			else
			{
				$out .= '<div class="s-app-id" data-s-app-id=""></div>'.
					'<div class="s-seat-no">'.$seat_no.'</div>';
			}
			$out .= '</li>';
		}
	}
	$out .= '</ul>';
	$out = str_replace('class="'.$cls.'"', 'class="'.$bg_cls.'"', $out).$out;
	$ret .= $out;
	$ret .= '<div class="no-print" style="clear:both;padding-top:6px">';
	$ret .= '<button type="button" class="no-print add-row" value="'.$cushion_cols.'">+ Blank Row</button>';
	$ret .= ' <button type="button" class="no-print dh-add-col" title="Add a column and re-flow applicants into it">+ Col</button>';
	$ret .= ' <button type="button" class="no-print dh-del-col" title="Remove a column and re-flow applicants">&minus; Col</button>';
	$ret .= ' <button type="button" class="no-print dh-blank-col" title="Add an empty column to drag applicants into">+ Blank Col</button>';
	$ret .= '</div>';
	$ret .= '</div>';
	return $ret;
}


// Seat aid pill (CW / CH) shown after the seat in the teacher and manager lists
// (same style as their "BR" backrest pill, $cls = tl-br / ml-br), the student chit
// (sc-flag) and the checking slip (cs-flag). Not for a chowky/chair-grid
// student: that seat already reads CW-/CH-, and the plan hides the mark there too.
function dh_seat_aid_pill($r, $cls)
{
	if (empty($r['aa_seat_aid']) || !empty($r['aa_chowky']) || !empty($r['aa_chair']))
		return '';
	if ($r['aa_seat_aid'] == 'CW')
		return '<span class="'.$cls.'" title="Chowky at this seat">CW</span>';
	if ($r['aa_seat_aid'] == 'CH')
		return '<span class="'.$cls.'" title="Chair at this seat">CH</span>';
	return '';
}

// Seat aid (CW chowky / CH chair) at a main/group-grid seat, set from the sitting
// and group-sitting plans: clicking the badge (or the "+" shown on hover) opens a
// small None / CW / CH menu that saves at once via seat-aid/%centre/%course.
// The plan pages print their own HTML (not the Drupal page template), so this
// returns a <script> block for the caller to append; '' after the first call.
function dh_seat_aid_js($centre, $course)
{
	$added = &drupal_static(__FUNCTION__);
	if ($added)
		return '';
	$added = TRUE;
	$js = <<<'JS'
(function ($) {
	var URL = "%URL%", TOKEN = "%TOKEN%", $menu = null;
	function closeMenu() { if ($menu) { $menu.remove(); $menu = null; } }
	function setBtn($b, aid) {
		$b.attr("data-aid", aid);
		if (aid) $b.removeClass("s-aid-add no-print").addClass("s-aid").text(aid).attr("title", "Chowky / chair at this seat");
		else $b.removeClass("s-aid").addClass("s-aid-add no-print").text("+").attr("title", "Mark chowky / chair at this seat");
	}
	$(document).on("click", ".sortable-m .s-aid-btn, .sortable-f .s-aid-btn", function (e) {
		e.preventDefault(); e.stopPropagation();
		var $b = $(this), aid = $b.attr("data-aid") || "";
		var appId = $b.closest("li").find(".s-app-id").attr("data-s-app-id");
		closeMenu();
		if (!appId) return;
		$menu = $("<div class=\"s-aid-menu no-print\"></div>");
		$.each([["", "None"], ["CW", "CW - Chowky"], ["CH", "CH - Chair"]], function (i, o) {
			$("<button type=\"button\"></button>").text(o[1]).toggleClass("sel", o[0] === aid).appendTo($menu).on("click", function (ev) {
				ev.stopPropagation(); closeMenu();
				if (o[0] === aid) return;
				$b.prop("disabled", true);
				$.post(URL, { a: appId, aid: o[0], token: TOKEN }, function (j) {
					$b.prop("disabled", false);
					if (j && j.status === "OK") setBtn($b, o[0]);
					else alert("Could not save: " + ((j && j.msg) || "unknown error"));
				}, "json").fail(function () { $b.prop("disabled", false); alert("Could not save. Please try again."); });
			});
		});
		var off = $b.offset();
		$menu.css({ top: off.top + $b.outerHeight() + 2, left: off.left }).appendTo("body");
	});
	$(document).on("click", function () { closeMenu(); });
	$(document).on("keydown", function (e) { if (e.key === "Escape") closeMenu(); });
	// The badge sits right after the student's own (hidden) copy of the seat
	// number. After a drag or a column re-flow, copy in the number of the seat the
	// student now stands on (same index in the background list).
	window.dhAidSync = function () {
		$(".main-div").each(function () {
			var $bg = $(this).find("ul[class*=bg-table]").first().children("li");
			$(this).find("ul[class*=sortable]").first().children("li").each(function (i) {
				if ($(this).find(".s-aid-btn").length)
					$(this).find(".seatnumber").first().text($bg.eq(i).find(".seatnumber").first().text());
			});
		});
	};
	$(document).on("sortstop", ".sortable-m, .sortable-f", function () { setTimeout(window.dhAidSync, 0); });
})(jQuery);
JS;
	return '<script>'.strtr($js, array(
		'%URL%' => url('seat-aid/'.(int) $centre.'/'.(int) $course),
		'%TOKEN%' => drupal_get_token('seat-aid'),
	)).'</script>';
}

// Save handler for the seat aid menu (route seat-aid/%centre_id/%course_id, JSON).
// Only '', 'CW' or 'CH', and only for an applicant of this course - or of its
// combined-seating course, since a plan can seat two courses together.
function dh_seat_aid_update($centre, $course)
{
	$out = array('status' => 'Failed', 'msg' => '');
	$a = isset($_POST['a']) ? (int) $_POST['a'] : 0;
	$aid = isset($_POST['aid']) ? (string) $_POST['aid'] : '';
	if (!isset($_POST['token']) || !drupal_valid_token($_POST['token'], 'seat-aid'))
		$out['msg'] = 'Session expired. Reload the page and try again.';
	elseif (!in_array($aid, array('', 'CW', 'CH'), true))
		$out['msg'] = 'Invalid value.';
	elseif ($a <= 0)
		$out['msg'] = 'Invalid applicant.';
	else
	{
		$courses = array((int) $course);
		$other = (int) db_query("select c_combined_seat_course from dh_course where c_id = :c", array(':c' => (int) $course))->fetchField();
		if ($other > 0)
			$courses[] = $other;
		$n = db_query("update dh_applicant_attended aa join dh_applicant a on a.a_id = aa.aa_applicant
			set aa.aa_seat_aid = :aid where a.a_id = :a and a.a_course in (:courses)",
			array(':aid' => $aid, ':a' => $a, ':courses' => $courses),
			array('return' => Database::RETURN_AFFECTED));
		if ($n)
			$out = array('status' => 'OK', 'msg' => '', 'aid' => $aid);
		else
			$out['msg'] = 'Applicant not found in this course.';
	}
	drupal_json_output($out);
	drupal_exit();
}

// dh_print_seats() merged into dh_render_seat_grid() (2026-08).


/**
 * Extract the per-group overrides that share the centre's Seating Configuration
 * (cs_seat_config), parsed with the standard INI parser. Format:
 *
 *   [RIGHT]                        ; section = Male
 *   SeatsPerRow = 5                ; hall default (also the group fallback)
 *   GROUP1-SeatsPerRow = 4         ; per-group override, prefixed GROUP<n>-
 *   GROUP1-SeatsPerRowChowky = 2
 *   GROUP2-SeatsPerRow = 5
 *   [LEFT]                         ; section = Female
 *   ...
 *
 * Returns $cfg[SECTION][GROUP][key] = value; keys without a GROUP<n>- prefix
 * are stored under group '' (the section-wide default). Per-row overrides use
 * GROUP<n>-Row-<r> (seats) and GROUP<n>-ChowkyRow-<r> (chowky).
 */
function dh_parse_group_seat_config($text)
{
	$cfg = array();
	if (!is_string($text) || trim($text) === '')
		return $cfg;
	$ini = parse_ini_string($text, true, INI_SCANNER_RAW);
	if (!is_array($ini))
		return $cfg;
	foreach ($ini as $section => $keys)
	{
		$section = strtoupper($section);
		if (!is_array($keys))
			continue;
		foreach ($keys as $k => $v)
		{
			if (preg_match('/^group\s*([0-9a-zA-Z]+)-(.+)$/i', $k, $m))
				$cfg[$section][$m[1]][$m[2]] = $v;   // group-specific key
			else
				$cfg[$section][''][$k] = $v;          // section-wide default
		}
	}
	return $cfg;
}


/**
 * Resolve grid dimensions for one group + section (gender). SeatsPerRow /
 * SeatsPerRowChowky fall back: group block -> section-wide default ('') ->
 * main hall config ($ini[$section]) -> hard defaults. Per-row overrides are
 * taken ONLY from the group's own GROUP<n>- block (never inherited from the
 * hall's Row-N), so group grids stay predictable.
 */
function dh_group_dims($gcfg, $ini, $section, $group)
{
	$grp = isset($gcfg[$section][$group]) ? $gcfg[$section][$group] : array();
	$def = isset($gcfg[$section]['']) ? $gcfg[$section][''] : array();

	$spr  = isset($grp['SeatsPerRow'])       ? (int)$grp['SeatsPerRow']       : (isset($def['SeatsPerRow'])       ? (int)$def['SeatsPerRow']       : (isset($ini[$section]['SeatsPerRow'])       ? (int)$ini[$section]['SeatsPerRow']       : 5));
	$sprc = isset($grp['SeatsPerRowChowky']) ? (int)$grp['SeatsPerRowChowky'] : (isset($def['SeatsPerRowChowky']) ? (int)$def['SeatsPerRowChowky'] : (isset($ini[$section]['SeatsPerRowChowky']) ? (int)$ini[$section]['SeatsPerRowChowky'] : 1));
	if ($spr  < 1) $spr  = 1;
	if ($sprc < 1) $sprc = 1;

	// Optional per-row overrides (1-based row number -> 0-based index), from the
	// group's own block only.
	$row_overrides = array();
	$chowky_overrides = array();
	foreach ($grp as $k => $v)
	{
		if (preg_match('/^chowkyrow-([0-9]+)$/i', $k, $m))
			$chowky_overrides[(int)$m[1] - 1] = (int)$v;
		elseif (preg_match('/^row-([0-9]+)$/i', $k, $m))
			$row_overrides[(int)$m[1] - 1] = (int)$v;
	}

	$seats_cols = $spr;
	foreach ($row_overrides as $c) if ($c > $seats_cols) $seats_cols = $c;
	$chowky_cols = $sprc;
	foreach ($chowky_overrides as $c) if ($c > $chowky_cols) $chowky_cols = $c;

	// Chowky placement and seat direction: group block -> section default -> hall
	// config -> '' (caller falls back to the gender's default).
	$cpos = isset($grp['ChowkyPosition']) ? $grp['ChowkyPosition'] : (isset($def['ChowkyPosition']) ? $def['ChowkyPosition'] : (isset($ini[$section]['ChowkyPosition']) ? $ini[$section]['ChowkyPosition'] : ''));
	$sdir = isset($grp['SeatDirection']) ? $grp['SeatDirection'] : (isset($def['SeatDirection']) ? $def['SeatDirection'] : (isset($ini[$section]['SeatDirection']) ? $ini[$section]['SeatDirection'] : ''));

	return array(
		'SeatsPerRow' => $spr, 'SeatsPerRowChowky' => $sprc,
		'row_overrides' => $row_overrides, 'chowky_overrides' => $chowky_overrides,
		'seats_cols' => $seats_cols, 'chowky_cols' => $chowky_cols,
		'chowky_position' => strtolower(trim((string)$cpos)),
		'seat_direction' => strtolower(trim((string)$sdir)),
	);
}


/**
 * Lay an ordered (seniority-sorted) list of students into a grid of the given
 * width. Fills row by row; a per-row override caps that specific row's width.
 * Returns array('grid' => [row][col] => student, 'maxrow' => int, 'maxcol' => int).
 */
function dh_group_allocate($students, $seats_per_row, $row_overrides = array(), $disabled = array())
{
	$grid = array();
	$row = 0; $col = 0; $maxcol = 0;
	if ($seats_per_row < 1) $seats_per_row = 1;
	$cap = isset($row_overrides[0]) ? $row_overrides[0] : $seats_per_row;
	if ($cap < 1) $cap = $seats_per_row;
	foreach ($students as $st)
	{
		// Wrap at the row end, and step over any disabled (left-empty) cell so the
		// student lands in the next real seat. Disabled cells are simply never
		// filled, so the renderer draws them as blank boxes.
		while (true)
		{
			if ($col >= $cap)
			{
				$row++; $col = 0;
				$cap = isset($row_overrides[$row]) ? $row_overrides[$row] : $seats_per_row;
				if ($cap < 1) $cap = $seats_per_row;
			}
			if (!empty($disabled) && isset($disabled[$row.'-'.$col])) { $col++; continue; }
			break;
		}
		$grid[$row][$col] = $st;
		if ($col > $maxcol) $maxcol = $col;
		$col++;
	}
	$maxrow = count($grid) ? max(array_keys($grid)) : 0;
	return array('grid' => $grid, 'maxrow' => $maxrow, 'maxcol' => $maxcol);
}


/**
 * Allocate group-wise seat positions (aa_group_seat_row / aa_group_seat_col),
 * kept separate from the main hall positions (aa_seat_row / aa_seat_col). Each
 * group/gender is packed into its own dimensions (dh_group_dims) in seniority
 * order. $force = full re-pack (clears then re-assigns everyone); otherwise only
 * students without a position yet are appended below the current bottom row, so
 * manually dragged arrangements are preserved.
 */
function dh_auto_allocate_group_seats($centre, $course, $force = false)
{
	if (!is_array($course))
		$course = array($course);

	$settings = db_query("select cs_seat_config from dh_center_setting where cs_center=$centre")->fetchField();
	if (dh_validate_seat_config($settings))
		return;   // invalid config - dh_generate_group_seating_plan will show the error
	$ini = array();
	if ($settings <> '')
		$ini = parse_ini_string($settings, true, INI_SCANNER_RAW);
	if (!isset($ini['LEFT']['gender']))  $ini['LEFT']['gender']  = 'F';
	if (!isset($ini['RIGHT']['gender'])) $ini['RIGHT']['gender'] = 'M';
	$gcfg = dh_parse_group_seat_config($settings);
	$male_section   = ($ini['RIGHT']['gender'] == 'M') ? 'RIGHT' : 'LEFT';
	$female_section = ($male_section == 'RIGHT') ? 'LEFT' : 'RIGHT';
	$section_for = array('M' => $male_section, 'F' => $female_section);

	if ($force)
		db_query("update dh_applicant_attended aa left join dh_applicant a on a.a_id=aa.aa_applicant set aa_group_seat_row=NULL, aa_group_seat_col=NULL where a_course in (".implode(",", $course).")");

	$q = "select a_id, aa_id, a_gender, aa_group, aa_chowky, aa_chair, aa_group_seat_row, aa_group_seat_col, ac_teacher from dh_applicant left join dh_applicant_course on a_id=ac_applicant left join dh_applicant_attended on a_id=aa_applicant left join dh_teacher t on ( ac_teacher_code = CONCAT(t_code,'-',t_gender )) where a_course in (".implode(",", $course).") and a_attended=1 and a_type='Student' order by  a_gender, IFNULL(ac_teacher,0) desc, IFNULL(t_seniority,0) desc, IFNULL(t_year_appointed,".date("Y").") , IFNULL(ac_60d,0) desc, IFNULL(ac_45d,0) desc, IFNULL(ac_30d,0) desc, IFNULL(ac_20d,0) desc, IFNULL(ac_tsc,0) desc, IFNULL(ac_spl,0) desc, IFNULL(ac_stp,0) desc, IFNULL(ac_10d,0) desc, IFNULL(ac_teen,0) desc, IFNULL(ac_service,0) desc, TIMESTAMPDIFF( YEAR, a_dob, CURDATE() ) desc";
	$result = db_query($q);
	$grids = array();
	while($r = $result->fetchAssoc())
	{
		$g = trim($r['aa_group']);
		if ($g === '') $g = 'Unassigned';
		$gender = strtoupper($r['a_gender']);
		if ($gender != 'M' && $gender != 'F') continue;
		$type = ($r['aa_chowky'] || $r['aa_chair']) ? 'chowky' : 'seats';
		$grids[$g][$gender][$type][] = $r;
	}

	foreach ($grids as $g => $byGender)
	{
		foreach (array('M', 'F') as $gender)
		{
			if (empty($byGender[$gender])) continue;
			$dims = dh_group_dims($gcfg, $ini, $section_for[$gender], $g);
			foreach (array('seats' => 'SeatsPerRow', 'chowky' => 'SeatsPerRowChowky') as $type => $sprk)
			{
				if (empty($byGender[$gender][$type])) continue;
				$ov  = ($type == 'seats') ? $dims['row_overrides'] : $dims['chowky_overrides'];

				// Students still needing a seat, and the current bottom row of this grid.
				$missing = array();
				$base_row = -1;
				foreach ($byGender[$gender][$type] as $st)
				{
					if ($st['aa_group_seat_row'] === null || $st['aa_group_seat_col'] === null)
						$missing[] = $st;
					elseif ((int)$st['aa_group_seat_row'] > $base_row)
						$base_row = (int)$st['aa_group_seat_row'];
				}
				if (empty($missing)) continue;

				$offset = $base_row + 1;
				// Empty seats for this group grid: the group's own, else the Main
				// Plan's (a group without its own plan inherits the Main Plan). Given
				// in absolute rows-from-front; shift to this batch's local rows.
				$dsec = $section_for[$gender];
				$ekey = ($type == 'seats') ? 'EmptySeats' : 'EmptyChowky';
				$gdir = dh_seat_direction($dims['seat_direction'], ($gender == 'M') ? LEFT_TO_RIGHT : RIGHT_TO_LEFT);
				$disabled = dh_empty_seat_set(isset($gcfg[$dsec][$g]) ? $gcfg[$dsec][$g] : array(), $ekey, $dims[$sprk], $gdir);
				if (empty($disabled))
					$disabled = dh_empty_seat_set(isset($gcfg[$dsec]['']) ? $gcfg[$dsec][''] : array(), $ekey, $dims[$sprk], $gdir);
				$disabled_local = array();
				foreach ($disabled as $dk => $dv)
				{
					$dp = explode('-', $dk);
					if ((int)$dp[0] >= $offset) $disabled_local[((int)$dp[0] - $offset).'-'.$dp[1]] = true;
				}

				$alloc = dh_group_allocate($missing, $dims[$sprk], $ov, $disabled_local);
				foreach ($alloc['grid'] as $rr => $cols)
					foreach ($cols as $cc => $st)
						db_update('dh_applicant_attended')
							->fields(array('aa_group_seat_row' => $rr + $offset, 'aa_group_seat_col' => $cc))
							->condition('aa_id', $st['aa_id'])->execute();
			}
		}
	}
}


/**
 * Persist drag-and-drop changes from the group-wise seating plan into
 * aa_group_seat_row / aa_group_seat_col. Mirrors dh_update_seating but targets
 * the group columns. Payload $_REQUEST['u'] is a JSON array of [a_id, row, col].
 */
function dh_update_group_seating($centre, $course)
{
	$updates = json_decode($_REQUEST['u']);
	if (!is_array($course))
		$course = array($course);
	if (is_array($updates))
	{
		foreach ($updates as $update)
		{
			$q = "update dh_applicant_attended aa left join dh_applicant a on a.a_id= aa.aa_applicant set aa_group_seat_row=:aa_seat_row, aa_group_seat_col=:aa_seat_col where a.a_id=:a_id and a_center=:a_center and a_course in (:a_course)";
			db_query($q, array(
				":aa_seat_row" => $update[1],
				":aa_seat_col" => $update[2],
				":a_id"        => $update[0],
				":a_center"    => $centre,
				":a_course"    => $course,
			));
		}
	}
	drupal_json_output(array('status' => 'OK'));
	exit;
}


/**
 * Group-wise seating plan: one page per zero-day group number. Each group's
 * students are laid out into that group's OWN dimensions, taken from the
 * centre's Seating Configuration (cs_seat_config) via GROUP<n>- prefixed keys.
 * A group with no such key falls back to the un-prefixed (hall) dimensions.
 * Seats are draggable and saved via "Store Seat Changes" (group columns).
 *
 * Because each group can have different dimensions, seat numbers here are local
 * to the group grid and need not match the main (full-hall) Seating Plan.
 */
function dh_generate_group_seating_plan($centre, $course, $pdf = '', $return_html = FALSE)
{
	global $base_url;
	if (!is_array($course))
		$course = array($course);

	$settings = db_query("select cs_seat_config from dh_center_setting where cs_center=$centre")->fetchField();
	$config_errors = dh_validate_seat_config($settings);
	if (!empty($config_errors))
		return dh_seat_config_error_output($centre, $config_errors, $pdf, $course);
	$alpha = db_query("select cs_seat_naming_conv from dh_center_setting where cs_center=$centre")->fetchField();
	$ini = array();
	if ($settings <> '')
		$ini = parse_ini_string($settings, true, INI_SCANNER_RAW);
	if (!isset($ini['LEFT']['gender']))
		$ini['LEFT']['gender'] = 'F';
	if (!isset($ini['RIGHT']['gender']))
		$ini['RIGHT']['gender'] = 'M';
	// Per-group overrides live in the SAME config, as GROUP<n>- prefixed keys.
	$gcfg = dh_parse_group_seat_config($settings);

	// Which INI section is Male / Female (usually RIGHT=M, LEFT=F).
	$male_section   = ($ini['RIGHT']['gender'] == 'M') ? 'RIGHT' : 'LEFT';
	$female_section = ($male_section == 'RIGHT') ? 'LEFT' : 'RIGHT';
	$section_for = array('M' => $male_section, 'F' => $female_section);
	$dir = array(
		'M' => ($ini['RIGHT']['gender'] == 'M') ? LEFT_TO_RIGHT : RIGHT_TO_LEFT,
		'F' => ($ini['LEFT']['gender'] == 'F')  ? RIGHT_TO_LEFT : LEFT_TO_RIGHT,
	);

	$course_name = '';
	$h = db_query("select c_name from dh_course where c_id in (".implode(",", $course).")");
	while($r = $h->fetchAssoc())
		$course_name .= $r['c_name']." / ";

	// Teachers per group (same source/format as the Day-0 teacher table).
	$group_teachers = array();
	$gt = db_query(
		"select ct_group, GROUP_CONCAT(concat(t_f_name, ' ', t_l_name) SEPARATOR ' | ') as tnames
		 from dh_course_teacher left join dh_teacher on t_id=ct_teacher
		 where ct_course in (".implode(",", $course).") and ct_status='Confirmed'
		 group by ct_group");
	while($tr = $gt->fetchAssoc())
		$group_teachers[trim($tr['ct_group'])] = $tr['tnames'];

	// Read the (already allocated) group seat positions.
	$q = "select a_id, aa_id, a_gender, a_old,  CONCAT_WS(' ', NULLIF(TRIM(a_f_name),''), NULLIF(TRIM(a_m_name),''), NULLIF(TRIM(a_l_name),'')) as 'Full Name', TIMESTAMPDIFF( YEAR, a_dob, CURDATE() ) as 'Age', ac_teen, ac_10d, ac_stp, ac_spl, ac_20d, ac_30d, ac_45d, ac_60d, ac_tsc, ac_teacher, aa_cell, aa_group, aa_acco, aa_section, aa_laundry, aa_valuable, aa_chowky, aa_chair, aa_backrest, aa_seat_aid, aa_group_seat_row, aa_group_seat_col  from dh_applicant left join dh_applicant_course on a_id=ac_applicant left join dh_applicant_attended on a_id=aa_applicant  left join dh_teacher t on ( ac_teacher_code = CONCAT(t_code,'-',t_gender )) where a_course in (".implode(",", $course).") and a_attended=1 and a_type='Student' order by  a_gender, IFNULL(ac_teacher,0) desc, IFNULL(t_seniority,0) desc, IFNULL(t_year_appointed,".date("Y").") , IFNULL(ac_60d,0) desc, IFNULL(ac_45d,0) desc, IFNULL(ac_30d,0) desc, IFNULL(ac_20d,0) desc, IFNULL(ac_tsc,0) desc, IFNULL(ac_spl,0) desc, IFNULL(ac_stp,0) desc, IFNULL(ac_10d,0) desc, IFNULL(ac_teen,0) desc, IFNULL(ac_service,0) desc, TIMESTAMPDIFF( YEAR, a_dob, CURDATE() ) desc";
	$result = db_query($q);

	// Build grids from stored group positions: $groups[label][GENDER][type][row][col] = student.
	$groups = array();
	$maxrow = array();
	$maxcol = array();
	$group_keys = array();
	while($r = $result->fetchAssoc())
	{
		$g = trim($r['aa_group']);
		if ($g === '')
			$g = 'Unassigned';
		$group_keys[$g] = $g;
		$gender = strtoupper($r['a_gender']);
		if ($gender != 'M' && $gender != 'F')
			continue;
		$type = ($r['aa_chowky'] || $r['aa_chair']) ? 'chowky' : 'seats';
		if ($r['aa_group_seat_row'] === null || $r['aa_group_seat_col'] === null)
			continue;
		$row = (int)$r['aa_group_seat_row'];
		$col = (int)$r['aa_group_seat_col'];
		$groups[$g][$gender][$type][$row][$col] = $r;
		if (!isset($maxrow[$g][$gender][$type]) || $row > $maxrow[$g][$gender][$type]) $maxrow[$g][$gender][$type] = $row;
		if (!isset($maxcol[$g][$gender][$type]) || $col > $maxcol[$g][$gender][$type]) $maxcol[$g][$gender][$type] = $col;
	}

	// Numeric groups ascending, 'Unassigned' last.
	$group_labels = array_values($group_keys);
	usort($group_labels, function($a, $b) {
		if ($a === 'Unassigned') return 1;
		if ($b === 'Unassigned') return -1;
		return intval($a) - intval($b);
	});

	$dl_name = dh_course_file_basename($centre, (is_array($course) ? reset($course) : $course), 'seating');
	$out = '<html><head><title>'.$dl_name.'</title>';
	$out .= '<script src="https://code.jquery.com/jquery-1.12.4.js"></script><script src="https://code.jquery.com/ui/1.12.1/jquery-ui.js"></script>';
	$out .= '<script src="'.$base_url.'/sites/all/modules/dh_manageapp/js/seat-store-confirm.js?v='.filemtime(drupal_get_path("module","dh_manageapp")."/js/seat-store-confirm.js").'"></script>';
	$out .= '<style>@import url("'.$base_url.'/sites/all/modules/dh_manageapp/css/seating.css?v='.filemtime(drupal_get_path("module","dh_manageapp")."/css/seating.css").'");</style>';
	$out .= '<style>.group-page{page-break-before: always;} .group-title{width:1000px;text-align:center;font-weight:bold;font-size:22px;margin-top:15px;} .group-empty{color:#888;padding:10px;}
		/* Keep CW-/CH- seat numbers on one line so chowky cells do not overflow.
		   (cwch is NOT shrunk here: a smaller prefix than the number would make the
		   foreground prefix and the background number misalign vertically.) */
		.s-seat-no{white-space:nowrap;}
		/* Clip any residual overflow so a cell can never bleed into the next one. */
		.ui-state-default{overflow:hidden;}</style>';
	$out .= '<script>
	$(function(){
		// Seat numbers live only in the fixed background layer; student cards live
		// only in the draggable layer. This way seat numbers stay put at their
		// location while students are dragged between them.
		// (Hidden, not emptied: keeps its width so a CW/CH seat-aid badge sits
		// right after the number.)
		$(".sortable-m .seatnumber, .sortable-f .seatnumber").css("visibility", "hidden");
		$(".bg-table-m, .bg-table-f").find(".s-acco, .s-cell, .s-name, .s-old-student, .s-age, .s-backrest").empty();

		// Easier drop: land where the CURSOR is (not >50% card overlap), with a
		// visible seat-sized "drop here" placeholder. Model is unchanged.
		$(".sortable-m, .sortable-f").sortable({ tolerance: "pointer", forcePlaceholderSize: true, placeholder: "dh-seat-ph", cursorAt: { left: 40, top: 20 }, opacity: 0.85 });
		$(".sortable-m, .sortable-f").disableSelection();
		$(document).on("mouseenter", ".sortable-m .ui-state-default, .sortable-f .ui-state-default", function(){ $(this).css({"cursor":"move"}); });

		/* Shorten an over-long name at a word boundary (same as the main plan):
		   keep whole leading words, then the first word that does not fit as just
		   its initial + "." (e.g. "Abhimanyu Singh Gaikwad Deshmukh" -> "Abhimanyu
		   Singh G."). Full name stays on hover. */
		$(".sortable-m .s-name, .sortable-f .s-name").each(function(){
		  var el = this;
		  if (el.scrollWidth <= el.clientWidth) return;
		  var full = el.textContent.replace(/\s+/g, " ").replace(/^ | $/g, "");
		  el.title = full;
		  var words = full.split(" "), kept = [];
		  for (var i = 0; i < words.length; i++) {
		    el.textContent = kept.concat([words[i]]).join(" ");
		    if (el.scrollWidth <= el.clientWidth) { kept.push(words[i]); continue; }
		    el.textContent = kept.concat([words[i].charAt(0) + "."]).join(" ");
		    while (el.scrollWidth > el.clientWidth && kept.length) {
		      kept.pop();
		      el.textContent = kept.concat([words[i].charAt(0) + "."]).join(" ");
		    }
		    break;
		  }
		});

		/* Room|cell (.s-acco): full font when it fits, shrink long ones to one line. */
		$(".sortable-m .s-acco, .sortable-f .s-acco").each(function(){
		  var el = this, fs = 14;
		  while (el.scrollWidth > el.clientWidth && fs > 9) { fs -= 0.5; el.style.fontSize = fs + "px"; }
		});

		$(document).on("click", ".add-row", function(){
			var $div = $(this).closest(".main-div, .chowky-div");
			var $fg = $div.find("ul[class*=sortable]").first();
			var $bg = $div.find("ul[class*=bg-table]").first();
			var cols = parseInt($div.find(".s-app-id[data-cols]").first().attr("data-cols"), 10) || parseInt($(this).val(), 10) || 1;
			for (var i=0; i<cols; i++) {
				$fg.prepend(\'<li class="ui-state-default"><div class="s-app-id" data-s-app-id=""></div></li>\');
				$bg.prepend(\'<li class="ui-state-default"></li>\');
			}
		});

		// Read each seat position: [app_id, row, col, section-id, section-label].
		var dhGroupSeatPos = function(){
			var arr = [];
			$(".ui-sortable li .s-app-id").each(function(){
				var closest_ul = $(this).closest("ul");
				var application_id = $(this).attr("data-s-app-id");
				var col_per_row = parseInt($(this).attr("data-cols"), 10);
				if (application_id) {
					var no_of_li = closest_ul.children("li").length;
					var current_li = $(this).closest("li").index() + 1;
					var current_position = no_of_li - current_li + 1;
					var student_row = Math.ceil(current_position / col_per_row) - 1;
					var student_column = (current_position % col_per_row) - 1;
					if (student_column == -1) student_column = col_per_row - 1;
					var $sec = $(this).closest("[data-section]");
					arr.push([application_id, student_row, student_column, $sec.attr("data-section") || "", $sec.attr("data-section-label") || ""]);
				}
			});
			return arr;
		};
		// Snapshot at load: lets us tell which sections actually changed, since the
		// plan is often worked on by several people (one per section) at once.
		var group_original = dhGroupSeatPos();

		// Students whose seat changed since the page loaded (not stored yet).
		function dhGroupChanged(){
			var originalMap = {};
			group_original.forEach(function(row){ originalMap[row[0]] = row.slice(0,3); });
			var changed = [];
			dhGroupSeatPos().forEach(function(row){
				var id = row[0];
				if (!originalMap[id] || JSON.stringify(originalMap[id]) !== JSON.stringify(row.slice(0,3))) {
					changed.push(row);
				}
			});
			return changed;
		}

		// The seat tools script asks this before a grid move reloads the page.
		window.dhSeatPendingCount = function(){ return dhGroupChanged().length; };

		$(".store-seat-changes").click(function(){
			var btn = $(this);
			var current_path = window.location.pathname;
			var update_path = current_path.replace("group-seating", "group-seating-update");
			var changed = dhGroupChanged();

			if (!changed.length) { alert("No seat changes to save."); return; }

			var secmap = {}, seclist = [];
			changed.forEach(function(row){
				var sid = row[3] || "?", slbl = row[4] || "Section";
				if (!secmap[sid]) { secmap[sid] = { id: sid, label: slbl, count: 0 }; seclist.push(secmap[sid]); }
				secmap[sid].count++;
			});

			dhSectionSaveConfirm(seclist, function(checkedIds){
				var toSave = [];
				changed.forEach(function(row){ if (checkedIds[row[3] || "?"]) toSave.push([row[0], row[1], row[2]]); });
				if (!toSave.length) return;   // no section kept -> save nothing
				// Every Store button (top and per section) goes off, so a save cannot be sent twice.
				$(".store-seat-changes").off("click").prop("disabled", true);
				btn.text("Processing... the seating plan will reload shortly.");
				$.getJSON(update_path, { u: JSON.stringify(toSave) })
					.done(function(json){
						if (json.status == "OK") { window.location = current_path; }
						else { alert("Update failed!\n" + (json.msg || "")); btn.text("Store Seat Changes").on("click"); }
					})
					.fail(function(){ alert("Update failed!"); btn.text("Store Seat Changes"); });
			});
		});
	});
	</script>';
	$out .= '</head><body>';
	$out .= '<div class="helptext no-print">
		<h2>Editing Group-wise Seating Plan:</h2>
		<p>One page per group, laid out using each group\'s own dimensions from the centre\'s Seating Configuration (GROUP&lt;n&gt;- keys; falls back to the hall dimensions). "Regenerate" (on the course page) re-packs all groups from the configuration; "Regenerate this section" (in each section) re-packs only that section.</p>
		<p>1- Check basic Hall Settings in <a href="/wiki-centre-settings">Center Settings</a>.</p>
		<p>2- Rearrange the plan by dragging and dropping student seats in grid.</p>
		<p>3- Create empty rows for a grid by clicking "+ Blank Row" button if needed.</p>
		<p>4- Adjust the columns of a grid: "+ Col" adds a column and re-flows the students to fill it; "&minus; Col" removes a column and re-flows; "+ Blank Col" inserts an empty column to drag students into. (Take effect after "Store Seat Changes".)</p>
		<p>5- Save Sitting arrangement changes by clicking "Store Seat Changes" button (at the top of the page, or in the bar of each section).</p>
		<p>6- Print by clicking "Print Seating Plan" button or CTL-P.</p>
		<p>7- Adjust print settings(Layout, Scale, Paper Size) as needed and print the seating plan.</p>
		<p>8- On top of each plan there are green buttons. "Print this section" makes one A4 PDF of just that plan (Male, Female or a single group). If a plan is big and looks too small on one A4, use "on 2 sheets" or "on 4 sheets": it prints the same plan bigger, split over 2 or 4 A4 papers.</p>
		<p>9- To mark a chowky or chair at a student\'s own seat: move the mouse over the student, click the small "+" next to the seat number and choose "CW - Chowky" or "CH - Chair". A small <span class="legend-aid">CW</span> or <span class="legend-aid">CH</span> mark shows next to the seat number. It is saved at once (no need to click "Store Seat Changes"), it moves with the student and it prints. To change or remove it, click the mark and choose again, or "None". This mark is different from the separate Chowky / Chair grid.</p>
		<p>10- To swap two students, or to move a student into an empty seat: in the bar of the section, click "Swap / Move seats". Click a student, then click another seat in the same grid. If that seat has a student, the two swap. If it is empty, the student moves there. Nobody else moves. Then click "Store Seat Changes". Click "Swap / Move seats" again to go back to drag and drop.</p>
		<p>11- Backrest: move the mouse over a student in the main grid, click the small "&#8942;" button and choose "Add backrest" or "Remove backrest". It is saved at once.</p>
		<p>12- To move a student between the main grid and the Chowky / Chair grid: click the small "&#8942;" button and choose "Move to chowky grid" (Chowky or Chair) or "Move to main grid" (with or without backrest). It is saved at once and the page reloads, so first store your seat changes. The student goes to a new row at the top of the other grid. Then use "Swap / Move seats" to put them in the right seat.</p>
		<p>13- To make only one section again (for example only Female, or only Group 1 - Male): click the red "Regenerate this section" button in the bar of that section. Only that section is made again from the Seating Configuration, in seniority order; the other sections stay as they are. First store your other seat changes. To make the whole plan again, use "Regenerate" on the course page.</p>
        <h3>Joining the 2-Page or 4-Page Seating Plan</h3>

        <p><strong>Step 1:</strong> If a dotted line is present, fold the printed page along the dotted line so that the strip outside the line folds behind the page. That strip is printed again on the other page, so nothing is lost.</p>

        <p><strong>Step 2:</strong> Join the pages using clear tape on both the front and back. Align the printed diamond marks carefully while joining the pages.</p>

        <ul>
          <li>For a <strong>2-page seating plan</strong>, join in this order: <strong>Page 1 → Page 2</strong></li>
          <li>For a <strong>4-page seating plan</strong>, join in this order: <strong>Page 1 → Page 2 → Page 3 → Page 4</strong></li>
        </ul>
		<p>Note: All help text and buttons will be ignored on print.</p>
		</div>
		<a class="no-print" href="'.$base_url.'/course/'.$centre.'/'.(is_array($course)?$course[0]:$course).'" style="margin-right:10px">&#8592; Back to Course page</a>
		<button class="no-print" onclick="window.print()">Print Seating Plan</button>
		<button type="button" class="no-print store-seat-changes">Store Seat Changes</button>'.dh_seat_regen_notice('all');

	if (count($group_labels) == 0)
		$out .= '<div class="group-empty">No attending students found for this course.</div>';

	// Editing tools (CW/CH mark, student menu, section buttons): live page only.
	$edit_tools = ($pdf == '' && !$return_html);
	// Each grid's later label start for this course (inc/seat-label-start.inc); 0 = normal.
	$label_starts = dh_seat_label_starts($course[0], 'group');
	$label_block = $edit_tools ? dh_seat_label_start_blocker($course[0]) : '';
	$first = true;
	$hc = dh_halls_owner_course(is_array($course) ? reset($course) : $course);   // once: the course whose halls apply
	foreach ($group_labels as $g)
	{
		$rendered_any = false;
		foreach (array('M' => 'MALE', 'F' => 'FEMALE') as $gender => $label)
		{
			if (!isset($groups[$g][$gender]['seats']) && !isset($groups[$g][$gender]['chowky']))
				continue;
			$rendered_any = true;

			/* Each gender of each group prints on its own page. */
			$page_class = $first ? '' : 'group-page';
			$out .= '<div class="dh-page-sep no-print"></div>';   // screen-only gap before every group page
			$first = false;
			$sec_id  = 'g'.trim($g).'_'.$gender;
			$sec_lbl = 'Group '.trim($g).dh_halls_tail($hc, trim($g), 'code').' - '.ucfirst(strtolower($label));
			$sec_long = 'Group '.trim($g).dh_halls_tail($hc, trim($g), 'name').' - '.ucfirst(strtolower($label));   // the per-section PDF title
			$out .= '<div class="seat-section '.$page_class.'" id="'.dh_seat_sec_anchor($sec_id).'" data-section="'.check_plain($sec_id).'" data-section-label="'.check_plain($sec_lbl).'"'.($sec_long !== $sec_lbl ? ' data-section-title="'.check_plain($sec_long).'"' : '').'>';
			$gt_names = isset($group_teachers[trim($g)]) ? trim($group_teachers[trim($g)]) : '';
			$teacher_part = ($gt_names !== '') ? ' ('.check_plain($gt_names).')' : '';
			$out .= dh_seat_plan_header('GROUP '.check_plain($g).check_plain(dh_halls_tail($hc, trim($g), 'name')).$teacher_part.' &ndash; '.$label.'<br>'.$course_name, 'group-title');
			$out .= '<div class="dh-print-bar no-print">'
				. l('&#128424; Print this section', 'seating-section-pdf/'.$centre.'/'.(is_array($course)?$course[0]:$course), array('html' => TRUE, 'query' => array('sec' => $sec_id, 'plan' => 'group'), 'attributes' => array('class' => array('dh-print-section'), 'target' => '_blank', 'title' => 'Print only this section as a page-filling A4 PDF')))
				. ' ' . l('&#128424; on 2 sheets', 'seating-section-pdf/'.$centre.'/'.(is_array($course)?$course[0]:$course), array('html' => TRUE, 'query' => array('sec' => $sec_id, 'plan' => 'group', 'sheets' => 2), 'attributes' => array('class' => array('dh-print-section'), 'target' => '_blank', 'title' => 'Print this section bigger, split across 2 A4 sheets to tape together')))
				. ' ' . l('&#128424; on 4 sheets', 'seating-section-pdf/'.$centre.'/'.(is_array($course)?$course[0]:$course), array('html' => TRUE, 'query' => array('sec' => $sec_id, 'plan' => 'group', 'sheets' => 4), 'attributes' => array('class' => array('dh-print-section'), 'target' => '_blank', 'title' => 'Print this section bigger, split across 4 A4 sheets to tape together')))
				. ($edit_tools ? dh_seat_section_tools_html().dh_seat_regen_link('group', $centre, (is_array($course)?$course[0]:$course), $sec_id, $sec_lbl).dh_seat_label_start_button('group', $sec_id, $sec_lbl, $alpha, $label_starts, $label_block).dh_seat_regen_notice($sec_id) : '')
				. '</div>';

			$dims = dh_group_dims($gcfg, $ini, $section_for[$gender], $g);

			$s_grid = isset($groups[$g][$gender]['seats'])  ? $groups[$g][$gender]['seats']  : array();
			$c_grid = isset($groups[$g][$gender]['chowky']) ? $groups[$g][$gender]['chowky'] : array();
			// Grid width follows the STORED positions, so a manual "+ Col" / "- Col"
			// (saved via Store Seat Changes) persists on reload - same as the main
			// plan (which is purely max-col driven). The configured width is only the
			// fallback for a grid that has no stored positions yet; the config drives
			// the layout at allocation/Regenerate time, not on every view.
			$s_cols = isset($maxcol[$g][$gender]['seats'])  ? $maxcol[$g][$gender]['seats']  + 1 : $dims['seats_cols'];
			$c_cols = isset($maxcol[$g][$gender]['chowky']) ? $maxcol[$g][$gender]['chowky'] + 1 : $dims['chowky_cols'];
			$s_mr = isset($maxrow[$g][$gender]['seats'])  ? $maxrow[$g][$gender]['seats']  : 0;
			$c_mr = isset($maxrow[$g][$gender]['chowky']) ? $maxrow[$g][$gender]['chowky'] : 0;

			$gdir = dh_seat_direction($dims['seat_direction'], $dir[$gender]);
			// $sec_id / $sec_lbl computed above at the section wrapper.
			// Cache the computed group seat label into aa_group_seat (same server-side
			// label logic as the main plan writes to aa_seat), so reports can show it.
			$gopts = array('write_seat' => true, 'write_col' => 'aa_group_seat',
				'seat_aid_edit' => $edit_tools, 'special_edit' => $edit_tools);
			if ($gopts['seat_aid_edit'])
				$out .= dh_seat_aid_js($centre, $course[0]);
			if ($edit_tools)
				$out .= dh_seat_tools_js($centre, $course[0]);
			if ($edit_tools)
				$out .= dh_seat_label_start_js($centre, $course[0], $alpha);
			$out_seats  = dh_render_seat_grid($s_grid, $s_cols, $s_mr, $gdir, 'main-div',   $alpha, $gopts + array('label_start' => dh_seat_label_start_of($label_starts, $sec_id, 'main')), $sec_id, $sec_lbl);
			$out_chowky = dh_render_seat_grid($c_grid, $c_cols, $c_mr, $gdir, 'chowky-div', $alpha, $gopts + array('label_start' => dh_seat_label_start_of($label_starts, $sec_id, 'chowky')), $sec_id, $sec_lbl);
			$chowky_pos = dh_chowky_position($dims['chowky_position'], $gdir);
			$out .= dh_layout_seats_chowky($out_seats, $out_chowky, $chowky_pos);
			$out .= '<div style="clear:both"></div><div class="teacher-seat">TEACHER</div>';
			$out .= '</div>';   /* close this gender's page */
		}

		if (!$rendered_any)
		{
			$page_class = $first ? '' : 'group-page';
			$out .= '<div class="dh-page-sep no-print"></div>';   // screen-only gap before every group page
			$first = false;
			$out .= '<div class="'.$page_class.'"><div class="group-empty">No students in group '.check_plain($g).'.</div></div>';
		}
	}

	$out .= '<script>
(function($){
  var DH_CONV = '.(int)$alpha.';
  function dhLetter(n){ n=parseInt(n,10); var s=""; do{ s=String.fromCharCode(65+(n%26))+s; n=Math.floor(n/26)-1; }while(n>=0); return s; }
  function dhLabel(col,row,st){ st=st||0; return (DH_CONV==2) ? (dhLetter(row)+(col+1+st)) : (dhLetter(col+st)+(row+1)); }
  function dhCellW($ul){ var li=$ul.children("li")[0]; return li ? li.getBoundingClientRect().width : 142; }
  function dhUls($div){ return { fg: $div.find("ul[class*=sortable]").first(), bg: $div.find("ul[class*=bg-table]").first() }; }
  function dhCurCols($div){ var v=$div.find(".s-app-id[data-cols]").first().attr("data-cols"); if(v) return parseInt(v,10); return parseInt($div.find(".add-row").first().val(),10)||1; }
  function dhBgCell(label,pfx){ var p=pfx?("<span class=\"cwch\">"+pfx+"</span>"):""; return "<li class=\"ui-state-default\"><div class=\"s-seat-no\"><div class=\"seat-no\">"+p+"<span class=\"seatnumber\">"+label+"</span></div></div></li>"; }
  function dhRelabelBg($bg,total,cols,pfx,st){ var newR=Math.ceil(total/cols), html=""; for(var i=0;i<total;i++){ var rft=Math.floor(i/cols), cir=i%cols, sc=(cols-1)-cir, sr=(newR-1)-rft; html+=dhBgCell((DH_CONV==0) ? String(sr*cols+sc+1+(st||0)) : dhLabel(sc,sr,st),pfx); } $bg[0].innerHTML=html; }
  function dhRefreshSortable($fg){ if($fg.hasClass("ui-sortable")){ try{ $fg.sortable("refresh"); }catch(e){} } if(window.dhAidSync) window.dhAidSync(); }
  function dhReflow($div,newC){
    if(newC<1) return;
    var u=dhUls($div); if(!u.fg.length) return; var pfx=u.fg.find(".cwch").first().text();  /* chowky/chair prefix, so reflowed bg numbers keep their alignment */
    var cw=dhCellW(u.fg);
    var apps=u.fg.children("li").filter(function(){ var a=this.querySelector(".s-app-id"); return a && a.getAttribute("data-s-app-id"); }).get();
    var A=apps.length; if(!A) return;
    var newR=Math.ceil(A/newC), total=newR*newC, numEmpty=total-A;
    apps.forEach(function(el){ if(el.parentNode) el.parentNode.removeChild(el); });
    var frag=""; for(var e=0;e<numEmpty;e++) frag+="<li class=\"ui-state-default\"></li>"; u.fg[0].innerHTML=frag;
    apps.forEach(function(el){ u.fg[0].appendChild(el); });
    u.fg.find(".s-app-id").attr("data-cols",newC);
    u.fg.css("width",(newC*(cw+1))+"px");
    dhRelabelBg(u.bg,total,newC,pfx,parseInt($div.attr("data-label-start")||"0",10)); u.bg.css("width",(newC*(cw+1))+"px");
    dhRefreshSortable(u.fg);
  }
  function dhBlankCol($div){
    var u=dhUls($div); if(!u.fg.length) return; var pfx=u.fg.find(".cwch").first().text();  /* chowky/chair prefix, so reflowed bg numbers keep their alignment */
    var C=dhCurCols($div), newC=C+1, cw=dhCellW(u.fg);
    var cells=u.fg.children("li").get(); u.fg[0].innerHTML="";
    for(var i=0;i<cells.length;i++){ if(i%C===0) u.fg.append("<li class=\"ui-state-default\"></li>"); u.fg[0].appendChild(cells[i]); }
    var total=u.fg.children("li").length;
    u.fg.find(".s-app-id").attr("data-cols",newC);
    u.fg.css("width",(newC*(cw+1))+"px");
    dhRelabelBg(u.bg,total,newC,pfx,parseInt($div.attr("data-label-start")||"0",10)); u.bg.css("width",(newC*(cw+1))+"px");
    dhRefreshSortable(u.fg);
  }
  $(document).on("click",".dh-add-col",function(){ var $d=$(this).closest(".main-div,.chowky-div"); dhReflow($d,dhCurCols($d)+1); });
  $(document).on("click",".dh-del-col",function(){ var $d=$(this).closest(".main-div,.chowky-div"); var C=dhCurCols($d); if(C>1) dhReflow($d,C-1); });
  $(document).on("click",".dh-blank-col",function(){ dhBlankCol($(this).closest(".main-div,.chowky-div")); });
})(jQuery);
</script>';

	$out .= '</body></html>';

	if ($return_html)
		return $out;

	if ($pdf <> '')
	{
		if (strpos($out, 'data-section-title=') !== FALSE)   // hall centres only: the hall tail has a UTF-8 middle dot
			$out = preg_replace('#<head>#i', '<head><meta charset="utf-8">', $out, 1);
		create_pdf_from_html($out, $pdf);
	}
	else
	{
		print $out;
		exit;
	}
}


/**
 * Grid renderer for the group-wise seating plan. Renders a single <ul> of
 * fixed-width <li> cells (which jQuery UI sortable turns into a drag grid) and
 * a "+ Blank Row" button. Does NOT write to the DB - saving is handled by
 * the Store Seat Changes flow (dh_update_group_seating). $max_row is the last
 * row index of the grid; $cushion_cols its width. Seat numbers are local to
 * this grid.
 */
// dh_print_group_seats() merged into dh_render_seat_grid() (2026-08).



function dh_update_seating($centre, $course)
{
  $updates = $_REQUEST['u'];
  $updates = json_decode($updates);
  // watchdog("sitting-update", print_r($updates, true));

  if (!is_array($course))
    $course = array($course);

  foreach($updates as $update)
  {
    $q ="update dh_applicant_attended aa left join dh_applicant a on a.a_id= aa.aa_applicant set aa_seat_row=:aa_seat_row, aa_seat_col=:aa_seat_col where a.a_id=:a_id and a_center=:a_center and a_course in (:a_course)";
    db_query($q,
      array(
        ":aa_seat_row" => $update[1],
        ":aa_seat_col" => $update[2],
        ":a_id" => $update[0],
        ":a_center" => $centre,
        ":a_course" => $course,
      )
    );
  }

    //$out['status'] = 'Failed';
    $out['status'] = 'OK';
    //$out['msg'] ="Invalid Group";
    drupal_json_output($out);
    exit;
}



/* Title-case a value only when it is stored fully upper-case (fixes shouty
   entries like "RETIRED POWER ENGINEER") while leaving already mixed-case and
   acronym-heavy values (M.Sc, BCOM) untouched. Blank/junk stay blank. */
function dh_day0_case($s)
{
	$s = trim($s);
	if ($s === '')
		return '';
	if (mb_strtoupper($s, 'UTF-8') === $s)
		return mb_convert_case($s, MB_CASE_TITLE, 'UTF-8');
	return $s;
}

/* Full name from parts (avoids the NULL-concat gap when a middle name is null);
   collapses the double space left by a missing middle name. */
function dh_day0_name($r)
{
	$name = trim($r['a_f_name'].' '.$r['a_m_name'].' '.$r['a_l_name']);
	$name = preg_replace('/\s+/', ' ', $name);
	// Title-case every word so mixed/shouty parts normalise (e.g. "Aagam KUSHAIL
	// Jain" -> "Aagam Kushail Jain", "Akash surendra ..." -> "Akash Surendra ...").
	return mb_convert_case($name, MB_CASE_TITLE, 'UTF-8');
}

/* Sentence-case a free-text value that is stored fully upper-case (long health /
   special-requirement notes), leaving already mixed-case text untouched. */
function dh_day0_sentence($s)
{
	$s = trim($s);
	if ($s === '' || mb_strtoupper($s, 'UTF-8') !== $s)
		return $s;
	$s = mb_strtolower($s, 'UTF-8');
	$s = preg_replace_callback('/(^|[.!?]\s+)(\p{L})/u',
		function ($m) { return $m[1].mb_strtoupper($m[2], 'UTF-8'); }, $s);
	return preg_replace('/\bi\b/', 'I', $s);   // keep the pronoun "I" capitalised
}

/* Clean a comma-joined language list: trim, drop blanks, de-dup (case-insensitive),
   title-case shouty tokens. */
function dh_day0_langs($raw)
{
	$seen = array();
	$out = array();
	foreach (explode(',', $raw) as $p)
	{
		$p = trim($p);
		$k = strtolower($p);
		if ($p !== '' && !isset($seen[$k]))
		{
			$seen[$k] = 1;
			$out[] = dh_day0_case($p);
		}
	}
	return implode(', ', $out);
}

/* Occupation (designation), dropping placeholder designations like None/NA/00. */
function dh_day0_occupation($r)
{
	$occ = dh_day0_case($r['a_occupation']);
	$des = trim($r['a_designation']);
	$junk = array('', 'none', 'na', 'n/a', 'nil', '-', '--', '.', '()', '00', '0');
	$is_junk = in_array(strtolower(trim($des, ' ()')), $junk);
	// Skip a designation that just repeats the occupation.
	$dup = strtolower($des) === strtolower(trim($r['a_occupation']));
	if ($des !== '' && !$is_junk && !$dup)
	{
		$des = dh_day0_case($des);
		return $occ !== '' ? $occ.' ('.$des.')' : $des;
	}
	return $occ;
}

function dh_zero_day_list($centre, $course, $pdf = '')
{
	global $base_url;
	$is_pdf = ($pdf <> '');

	$dl_name = dh_course_file_basename($centre, $course, '0-day');
	$out = '<title>'.$dl_name.'</title>';
	$out .= '<style>@import url("'.$base_url.'/sites/all/modules/dh_manageapp/css/day0-list.css");</style>';

	$temp = db_query("select c_name,td_val3 from dh_course c left join  dh_type_detail td on c.c_course_type=td.td_id where c_id=$course")->fetchAssoc();
	$course_name = $temp['c_name'];
	$c_type = strtolower($temp['td_val3']);
	$is_lc = ($c_type == 'lc');

	$by_conf = (isset($_REQUEST['conf']) && ($_REQUEST['conf'] == 1));
	$orderby = " order by a_type desc, a_gender, a_old DESC, a_f_name, a_l_name, IFNULL(ac_teacher,0) desc, IFNULL(ac_60d,0) desc, IFNULL(ac_45d,0) desc, IFNULL(ac_30d,0) desc, IFNULL(ac_20d,0) desc, IFNULL(ac_tsc,0) desc, IFNULL(ac_spl,0) desc, IFNULL(ac_stp,0) desc, IFNULL(ac_10d,0) desc, IFNULL(ac_teen,0) desc, TIMESTAMPDIFF( YEAR, a_dob, CURDATE() ) desc";
	if ($by_conf)
		$orderby = " order by LEFT(a_conf_no, 2), CAST(SUBSTRING(a_conf_no, 3) AS UNSIGNED)";

	$q = "select a_id, a_gender, a_type, a_old, a_f_name, a_m_name, a_l_name, TIMESTAMPDIFF( YEAR, a_dob, CURDATE() ) as 'Age', a_city_str, a_conf_no , a_mob_country, a_phone_mobile, a_email,a_learn_about_vip, a_willing_to_serve, ac_teen, ac_10d, ac_stp, ac_spl, ac_20d, ac_30d, ac_45d, ac_60d, ac_tsc, ac_teacher, a_occupation, a_designation, a_education, a_lang_1, a_lang_2, a_langs, a_lang_discourse, ci.c_name as 'City', al_special_req_details, al_at_year, ae_desc_physical, ae_desc_mental, ae_pregnant, ae_pregnant_detail, co.c_name as 'Country', a_source from dh_applicant left join dh_applicant_course on a_id=ac_applicant left join dh_applicant_extra ae on a_id=ae_applicant left join dh_applicant_lc on a_id=al_applicant left join dh_city ci on a_city=ci.c_id left join dh_country co on (a_country=co.c_code) where a_course='$course' and a_status in ('Confirmed', 'Expected', 'ReConfirmation', 'Attended') $orderby";
	$result = db_query($q);
	$data['M']['old'] = $data['M']['new'] = $data['F']['old'] = $data['F']['new'] = array();
	while($r = $result->fetchAssoc())
		$data[strtoupper($r['a_gender'])][$r['a_old']?'old':'new'][] = $r;

	// Column spec: key => [label, colgroup-class]. Toggleable columns are named
	// in $toggle. One spec for a normal course, one for a long course.
	if (!$is_lc)
	{
		$cols = array(
			'sr'       => array('Sr', 'c-sr'),
			'conf'     => array('Conf No', 'c-conf'),
			'student'  => array('Student', 'c-student'),
			'courses'  => array('Crs', 'c-courses'),
			'edu'      => array('Education', 'c-edu'),
			'age'      => array('Age', 'c-age'),
			'city'     => array('City', 'c-city'),
			'occ'      => array('Occupation', 'c-occ'),
			'contact'  => array('Contact Details', 'c-contact'),
			'comments' => array('Recom. / Comments', 'c-comments'),
		);
		$toggle = array('occ' => 'Occupation', 'contact' => 'Contact', 'comments' => 'Comments');
	}
	else
	{
		$cols = array(
			'sr'      => array('Sr', 'l-sr'),
			'conf'    => array('Conf No', 'l-conf'),
			'student' => array('Student', 'l-student'),
			'courses' => array('Crs', 'l-courses'),
			'city'    => array('City / Country', 'l-city'),
			'age'     => array('Age', 'l-age'),
			'langs'   => array('Languages', 'l-langs'),
			'health'  => array('Health Problems', 'l-health'),
			'special' => array('Special Requirement', 'l-special'),
			'10d'     => array('10d', 'l-10d'),
			'stp'     => array('STP', 'l-stp'),
			'tsc'     => array('TSC', 'l-tsc'),
			'20d'     => array('20d', 'l-20d'),
			'30d'     => array('30d', 'l-30d'),
			'45d'     => array('45d', 'l-45d'),
			'60d'     => array('60d', 'l-60d'),
			'contact' => array('Contact', 'l-contact'),
		);
		$toggle = array('health' => 'Health', 'special' => 'Special Req', 'contact' => 'Contact');
	}
	$ncol = count($cols);

	$title = '<div class="header-day0"><div class="title">Day 0 List</div>'.
			'<div class="title-head">'.check_plain($course_name).'</div></div>';
	$out .= $title;

	// Screen-only toolbar: sort toggle + column hide/show (skipped for PDF).
	if (!$is_pdf)
	{
		$base = $base_url."/day0-list/$centre/$course";
		$out .= '<div class="day0-toolbar no-print">';
		$out .= '<span class="grp"><a href="'.$base_url.'/course/'.$centre.'/'.$course.'">&#8592; Back to Course page</a> &middot; '
			.'<a href="#" onclick="window.print();return false;">Print</a></span>';
		$out .= '<span class="grp"><b>Sort:</b> '
			.'<a class="'.($by_conf?'':'active').'" href="'.$base.'">Name</a> &middot; '
			.'<a class="'.($by_conf?'active':'').'" href="'.$base.'?conf=1">Confirmation no.</a></span>';
		$out .= '<span class="grp"><b>Columns:</b>';
		foreach ($toggle as $key => $lbl)
			$out .= ' <button type="button" class="col-toggle" data-toggle-col="'.$key.'">'.check_plain($lbl).'</button>';
		$out .= '</span>';
		$out .= '</div>';
	}

	$gender = array('M', 'F');
	$type = array('old', 'new');
	$first_block = true;

	foreach($gender as $g)
	{
		foreach ($type as $t)
		{
			$total = count($data[$g][$t]);
			if ($total == 0)
				continue;

			// Each gender/type block (Male-Old, Male-New, Female-Old, Female-New)
			// starts on its own printed page; the first non-empty block stays on
			// page 1 (page-break-before on it would leave a blank first page).
			$brk = $first_block ? '' : ' day0-break';
			$first_block = false;

			// Every section after the first starts with the list title again (the first
			// one has it at the top of the page), so each printed section is labelled.
			$out .= '<div class="day0-block'.$brk.'">'.($brk ? $title : '').'<div class="day0-scroll"><table class="table-day0-list"><colgroup>';
			foreach ($cols as $key => $c)
				$out .= '<col class="'.$c[1].' d0-'.$key.'">';
			$out .= '</colgroup><thead>';
			// Block-info row (repeats on print), then the column-header row.
			$out .= '<tr><th class="day0-blockinfo" colspan="'.$ncol.'">'
				.(($g=='M')?'Male':'Female').'<span class="sep">|</span>'.ucfirst($t).' students'
				.'<span class="sep">|</span><span class="cnt">'.$total.' total</span></th></tr>';
			$out .= '<tr>';
			foreach ($cols as $key => $c)
			{
				$lbl = check_plain($c[0]);
				if (isset($toggle[$key]))          // wrap so JS can hide the content (not the cell)
					$lbl = '<span class="d0c">'.$lbl.'</span>';
				$out .= '<th class="'.$c[1].' d0-'.$key.'">'.$lbl.'</th>';
			}
			$out .= '</tr></thead><tbody>';

			$i = 1;
			foreach ($data[$g][$t] as $r)
			{
				$cell = array();
				$cell['sr'] = $i++;
				$cell['conf'] = check_plain($r['a_conf_no']);

				$name = check_plain(dh_day0_name($r));
				if ($r['ac_teacher'])
					$name .= ' <span style="color:#888">(AT-'.check_plain($r['al_at_year']).')</span>';
				elseif ($r['a_type'] == 'Sevak')
					$name .= ' <span style="color:#888">(Sevak)</span>';
				$cell['student'] = $name;

				$cell['courses'] = $r['ac_10d']+$r['ac_stp']+$r['ac_spl']+$r['ac_20d']+$r['ac_30d']+$r['ac_45d']+$r['ac_60d']+$r['ac_tsc'];

				$city = ($r['City'] <> '') ? $r['City'] : $r['a_city_str'];

				if (!$is_lc)
				{
					$cell['edu'] = check_plain(trim($r['a_education']));
					$cell['age'] = check_plain($r['Age']);
					$cell['city'] = check_plain(dh_day0_case($city));
					$cell['occ'] = check_plain(dh_day0_occupation($r));

					$cc = trim($r['a_mob_country']);
					$ph = trim($r['a_phone_mobile']);
					$em = trim($r['a_email']);
					$contact = '';
					if ($ph !== '')
						$contact .= '<div class="ph">M: '.($cc!==''?'('.check_plain($cc).') ':'').check_plain($ph).'</div>';
					if ($em !== '')
						$contact .= '<div class="em">'.check_plain(strtolower($em)).'</div>';
					$cell['contact'] = $contact;

					$comments = check_plain(trim($r['a_learn_about_vip']));
					if ($r['a_willing_to_serve'])
						$comments .= ($comments!==''?' ':'').'<em>Can serve</em>';
					if ($r['a_lang_discourse'])
						$comments .= '<div>'.check_plain($r['a_lang_discourse']).'</div>';
					if ($r['ae_pregnant'])
						$comments .= '<div>Pregnant (month: '.check_plain($r['ae_pregnant_detail']).')</div>';
					$cell['comments'] = $comments;
				}
				else
				{
					if (strtoupper($r['Country']) == 'INDIA')
						$cell['city'] = check_plain(dh_day0_case($city));
					else
						$cell['city'] = check_plain(dh_day0_case($r['Country']));
					$cell['age'] = check_plain($r['Age']);

					if ($r['a_source'] == 'ExtApp')
						$langs = dh_day0_langs($r['a_lang_discourse']);
					else
						$langs = dh_day0_langs($r['a_lang_discourse'].','.$r['a_lang_1'].','.$r['a_lang_2'].','.$r['a_langs']);
					$cell['langs'] = check_plain($langs);
					$cell['health'] = check_plain(dh_day0_sentence(trim($r['ae_desc_physical'].' '.$r['ae_desc_mental'])));
					$cell['special'] = check_plain(dh_day0_sentence($r['al_special_req_details']));
					$cell['10d'] = check_plain($r['ac_10d']);
					$cell['stp'] = check_plain($r['ac_stp']);
					$cell['tsc'] = check_plain($r['ac_tsc']);
					$cell['20d'] = check_plain($r['ac_20d']);
					$cell['30d'] = check_plain($r['ac_30d']);
					$cell['45d'] = check_plain($r['ac_45d']);
					$cell['60d'] = check_plain($r['ac_60d']);
					$cc = trim($r['a_mob_country']);
					$ph = trim($r['a_phone_mobile']);
					$cell['contact'] = $ph!=='' ? '<div class="ph">M: '.($cc!==''?'('.check_plain($cc).') ':'').check_plain($ph).'</div>' : '';
				}

				$out .= '<tr>';
				foreach ($cols as $key => $c)
				{
					$v = isset($cell[$key]) ? $cell[$key] : '';
					if (isset($toggle[$key]))      // wrap so JS can hide the content (not the cell)
						$v = '<span class="d0c">'.$v.'</span>';
					$out .= '<td class="'.$c[1].' d0-'.$key.'">'.$v.'</td>';
				}
				$out .= '</tr>';
			}
			$out .= '</tbody></table></div></div>';
		}
	}

	if ($is_pdf)
	{
		create_pdf_from_html($out, $pdf);
		return;
	}

	// Self-contained column hide/show (no jQuery). Columns carry a d0-<key> class
	// on col/th/td. To hide a column we keep the <td> in place (so later cells do
	// NOT shift into the wrong <col> widths), collapse the <col> width to 0, zero
	// the cell padding, and display:none the content wrapper - the last part is
	// what stops the hidden text from still reserving row height (visibility:
	// collapse leaves that height behind, which bloated the print to 1-2 rows/page).
	$out .= '<script>
document.addEventListener("click", function(e){
	var b = e.target.closest ? e.target.closest("[data-toggle-col]") : null;
	if (!b) return;
	var hide = b.classList.toggle("off");
	var els = document.querySelectorAll(".d0-" + b.getAttribute("data-toggle-col"));
	for (var i = 0; i < els.length; i++) {
		var el = els[i];
		if (el.tagName === "COL") { el.style.width = hide ? "0" : ""; continue; }
		el.style.paddingLeft = el.style.paddingRight = hide ? "0" : "";
		var w = el.querySelector(".d0c");
		if (w) w.style.display = hide ? "none" : "";
	}
});
</script>';
	print $out;
	exit;
}


/* One #|Name|Room|Cell group for the cell list. $idx is the position in the
   sorted batch; $keys are its cell numbers. Blank cells for an empty slot.
   $show_room = FALSE leaves out the Room cell (the list's "Room: Hide" option). */
function dh_cell_list_pair($cd, $keys, $idx, $valkey = 'cell', $fixtitle = 'Fixed cell - kept when the list is regenerated', $show_room = TRUE)
{
	if (!isset($keys[$idx]))
		return '<td class="cl-idx"></td><td class="cl-name"></td>'.($show_room ? '<td class="cl-room"></td>' : '').'<td class="cl-cell"></td>';
	$k = $keys[$idx];
	return '<td class="cl-idx">'.($idx + 1).'</td>'
		.'<td class="cl-name">'.check_plain($cd[$k]['name']).'</td>'
		.($show_room ? '<td class="cl-room">'.check_plain($cd[$k]['room']).'</td>' : '')
		.'<td class="cl-cell">'.check_plain($cd[$k][$valkey])
			.(!empty($cd[$k]['fixed']) ? '<span class="cl-fixed no-print" title="'.$fixtitle.'">&#9679;</span>' : '')
			.'</td>';
}

/**
 * Unified printable seat list for cells AND dining. One code path; the resource
 * descriptor supplies the columns/config and a few labels differ. $mode is
 * 'main' or 'group'. Cells additionally show the age range per section.
 */
function dh_alloc_list($centre, $course, $resource = 'cell', $mode = 'main', $debug = 0, $pdf = '')
{
	global $base_url;
	module_load_include('inc', 'dh_manageapp', 'inc/allocate');
	$desc = dh_alloc_descriptor($resource);
	$iscell = ($resource === 'cell');
	$mode = ($mode === 'group') ? 'group' : 'main';
	$col = ($mode === 'group') ? $desc['group_col'] : $desc['main_col'];
	$fixcol = ($mode === 'group') ? $desc['group_fixed_col'] : $desc['fixed_col'];
	$batchcol = $desc['batch_col'];

	// Per-resource labels / slugs; everything else below is shared.
	$noun       = $iscell ? 'Cell' : 'Dining Seat';                 // column header + sort label
	$sort_key   = $iscell ? 'cell' : 'seat';                        // ?sort=<key> = natural value order
	$title_txt  = ($mode === 'group' ? 'Group-wise ' : '').($iscell ? 'Cell List' : 'Dining List');
	$route_slug = ($mode === 'group' ? 'group-' : '').($iscell ? 'cell-list' : 'dining-list');
	$file_slug  = $iscell ? $route_slug : (($mode === 'group' ? 'group-' : '').'dining');
	$fix_title  = $iscell ? 'Fixed cell - kept when the list is regenerated' : 'Fixed dining seat - kept when the list is regenerated';
	$fix_word   = $iscell ? 'cell' : 'dining seat';
	$show_age   = TRUE;   // both cell and dining lists show the age range per section

	// Only list servers when this centre configures a _SERVER range for this
	// resource (mirrors the engine, which allocates to servers only then).
	$cfg_srv = db_query("select ".$desc['config']." from dh_center_setting where cs_center=:c", array(':c' => $centre))->fetchField();
	$ini_srv = ($cfg_srv !== '' && $cfg_srv !== null) ? parse_ini_string($cfg_srv, true, INI_SCANNER_RAW) : array();
	$type_filter = dh_alloc_has_server_config(is_array($ini_srv) ? $ini_srv : array()) ? '' : " and a_type='Student'";

	$sort = (isset($_REQUEST['sort']) && $_REQUEST['sort'] == $sort_key) ? $sort_key : 'name';
	$cols = (isset($_REQUEST['cols']) && $_REQUEST['cols'] == 2) ? 2 : 1;
	// ?room=0 hides the Room column (screen and print); shown by default.
	$show_room = !(isset($_REQUEST['room']) && $_REQUEST['room'] === '0');
	// Cell lists only (main and group-wise), screen only: ?part=old | new shows just the
	// Old or the New students' sections, so one part can be printed. Servers (old students
	// by definition, labelled "Server") are their own group: they show only under All.
	$part = ($iscell && $pdf === '' && isset($_REQUEST['part']) && in_array($_REQUEST['part'], array('old', 'new'), TRUE)) ? $_REQUEST['part'] : '';
	$gender = array('M', 'F');
	$data = array('M' => array(), 'F' => array());
	$age_range = array();
	$course_name = db_query("select c_name from dh_course where c_id=$course")->fetchField();

	$q = "select a_id, aa_id, a_gender, a_old, concat(a_f_name, ' ',a_m_name, ' ',a_l_name) as 'Full Name', TIMESTAMPDIFF( YEAR, a_dob, CURDATE() ) as 'Age', ac_teen, ac_10d, ac_stp, ac_spl, ac_20d, ac_30d, ac_45d, ac_60d, ac_tsc, ac_teacher, aa_group, aa_section, aa_acco, a_type, $col as val, $fixcol as fixed, IFNULL($batchcol,0) as batch
		from dh_applicant left join dh_applicant_course on a_id=ac_applicant left join dh_applicant_attended on a_id=aa_applicant left join dh_teacher on (ac_teacher_code = CONCAT(t_code, '-', t_gender))
		where a_course='$course' and a_attended=1 $type_filter
		order by a_gender, IFNULL(ac_teacher,0) desc, IFNULL(t_seniority,0) desc, IFNULL(t_year_appointed,".date("Y")."), IFNULL(ac_60d,0) desc, IFNULL(ac_45d,0) desc, IFNULL(ac_30d,0) desc, IFNULL(ac_20d,0) desc, IFNULL(ac_tsc,0) desc, IFNULL(ac_spl,0) desc, IFNULL(ac_stp,0) desc, IFNULL(ac_10d,0) desc, IFNULL(ac_teen,0) desc, TIMESTAMPDIFF( YEAR, a_dob, CURDATE() ) desc, a_id";
	$result = db_query($q);
	$has_fixed = false;
	while ($r = $result->fetchAssoc())
	{
		if ($r['fixed']) $has_fixed = true;
		$name = $r['Full Name'];
		if ($debug) $name .= ' ('.$r['Age'].')';
		$room = $r['aa_section'].'-'.$r['aa_acco'];
		if ($room === '-') $room = '';
		// Servers (Sevak) are a separate group after the students; bucket by class,
		// gender, old/new and batch. Key by applicant id so shared/blank values
		// never collapse two people into one entry.
		$G = strtoupper($r['a_gender']);
		$cl = (strtolower($r['a_type']) === 'sevak') ? 'server' : 'student';
		$b = (int) $r['batch'];
		$data[$G][$cl][$r['a_old']][$b][$r['a_id']] = array('name' => $name, 'room' => $room, 'val' => $r['val'], 'fixed' => $r['fixed']);
		if (!isset($age_range[$G][$cl][$r['a_old']][$b]))
			$age_range[$G][$cl][$r['a_old']][$b] = array('lower' => $r['Age'], 'upper' => 0);
		if ($r['Age'] > $age_range[$G][$cl][$r['a_old']][$b]['upper']) $age_range[$G][$cl][$r['a_old']][$b]['upper'] = $r['Age'];
		if ($r['Age'] < $age_range[$G][$cl][$r['a_old']][$b]['lower']) $age_range[$G][$cl][$r['a_old']][$b]['lower'] = $r['Age'];
	}

	$dl_name = dh_course_file_basename($centre, $course, $file_slug.($part !== '' ? '-'.$part : ''));
	$out = '<html><head><title>'.$dl_name.'</title>';
	$out .= '<style>@import url("'.$base_url.'/sites/all/modules/dh_manageapp/css/cell-list.css?v=20261007");</style>';
	$out .= '</head><body>';
	$out .= '<div class="header-day0 no-print"><div align="center" class="title"><b>'.$title_txt.'</b></div>'.
			'<div align="center" class="title-head">'.$course_name.'</div></div>';
	$sort_base = $route_slug.'/'.$centre.'/'.$course;
	$keep_cols = ($cols == 2) ? array('cols' => 2) : array();
	$keep_sort = ($sort == $sort_key) ? array('sort' => $sort_key) : array();
	$keep_room = $show_room ? array() : array('room' => 0);
	$keep_part = ($part !== '') ? array('part' => $part) : array();
	// "Pages: All / Old / New" (cell lists only); keeps the sort, columns and room choice.
	// One unbreakable group, so the label never wraps away from its choices.
	$part_links = '';
	if ($iscell)
	{
		$keep_view = $keep_sort + $keep_cols + $keep_room;
		$part_links = ' &nbsp;&nbsp;&bull;&nbsp;&nbsp; <span class="cl-pages" style="white-space:nowrap">Pages: '.
			($part === '' ? '<b>All</b>' : l('All', $sort_base, array('query' => $keep_view))).
			' &middot; '.
			($part === 'old' ? '<b>Old</b>' : l('Old', $sort_base, array('query' => array('part' => 'old') + $keep_view))).
			' &middot; '.
			($part === 'new' ? '<b>New</b>' : l('New', $sort_base, array('query' => array('part' => 'new') + $keep_view))).
			'</span>';
	}
	$out .= '<div class="cl-sort no-print"><a href="'.$base_url.'/course/'.$centre.'/'.$course.'">&#8592; Back to Course page</a>'.
		' &nbsp;&nbsp;&bull;&nbsp;&nbsp; <a href="'.$base_url.'/'.$resource.'-workbench/'.$centre.'/'.$course.'?plan='.$mode.'">&#8592; Back to Workbench</a>'.
		' &nbsp;&nbsp;&bull;&nbsp;&nbsp; Sort by: '.
		($sort == 'name' ? '<b>Name</b>' : l('Name', $sort_base, array('query' => array('sort' => 'name') + $keep_cols + $keep_room + $keep_part))).
		' &middot; '.
		($sort == $sort_key ? '<b>'.$noun.'</b>' : l($noun, $sort_base, array('query' => array('sort' => $sort_key) + $keep_cols + $keep_room + $keep_part))).
		' &nbsp;&nbsp;&bull;&nbsp;&nbsp; Columns: '.
		($cols == 1 ? '<b>1</b>' : l('1', $sort_base, array('query' => $keep_sort + $keep_room + $keep_part))).
		' &middot; '.
		($cols == 2 ? '<b>2</b>' : l('2', $sort_base, array('query' => array('cols' => 2) + $keep_sort + $keep_room + $keep_part))).
		' &nbsp;&nbsp;&bull;&nbsp;&nbsp; Room: '.
		($show_room ? '<b>Show</b>' : l('Show', $sort_base, array('query' => $keep_sort + $keep_cols + $keep_part))).
		' &middot; '.
		(!$show_room ? '<b>Hide</b>' : l('Hide', $sort_base, array('query' => array('room' => 0) + $keep_sort + $keep_cols + $keep_part))).
		$part_links.
		' &nbsp;&nbsp;&bull;&nbsp;&nbsp; <a href="#" onclick="window.print();return false;">Print</a>'.
		'</div>';
	if ($has_fixed)
		$out .= '<div class="cl-fixed-note no-print"><span class="cl-fixed">&#9679;</span> A red dot means the '.$fix_word.' is <b>fixed</b> &ndash; it is kept as-is when the list is regenerated. (Shown on screen only, not in print.)</div>';
	// Outer table: its <thead> is the document title, reprinted at the top of every
	// printed page (the reliable running-header technique).
	$out .= '<table class="cl-doc"><thead><tr><td class="cl-doc-cell">'.
		'<div class="cl-dt-main">'.$title_txt.'</div><div class="cl-dt-sub">'.check_plain($course_name).'</div>'.
		'</td></tr></thead><tbody><tr><td class="cl-doc-body">';
	$out .= '<div class="main-div">';
	$first = true;
	foreach ($gender as $g)
	{
		foreach (array('student', 'server') as $cl)
		{
		for ($i = 1; $i >= 0; $i--)
		{
			if (empty($data[$g][$cl][$i])) continue;
			// "Pages: Old / New": only that part's student sections; servers only under All.
			if ($part !== '' && ($cl === 'server' || ($part === 'old') !== ($i == 1))) continue;
			$batches = $data[$g][$cl][$i];
			ksort($batches, SORT_NUMERIC);              // Batch 1 before Batch 2, ...
			$num_batches = count($batches);             // label "Batch N" only when more than one
			$cat_first = true;                           // first batch of a category starts a new page
			foreach ($batches as $batch => $seat_data)
			{
				if (!$debug)
				{
					if ($sort == $sort_key)
						uasort($seat_data, function($a, $b){ return strnatcasecmp($a['val'], $b['val']); });  // natural value order
					else
						uasort($seat_data, function($a, $b){ return strcasecmp($a['name'], $b['name']); });     // by name
				}
				$keys = array_keys($seat_data);
				$n = count($keys);
				// Servers are always old, so drop the Old/New prefix for them.
				$label = ($cl === 'server' ? ($g == 'M' ? 'Male' : 'Female').' Server' : ($i ? 'Old' : 'New').' '.($g == 'M' ? 'Male' : 'Female')).($num_batches > 1 ? ' Batch '.($batch + 1) : '');
				if ($show_age)
					$label .= ' ('.$age_range[$g][$cl][$i][$batch]['lower'].'&ndash;'.$age_range[$g][$cl][$i][$batch]['upper'].' yrs)';
				if ($cols == 2) { $trows = (int) ceil($n / 2); $colspan = $show_room ? 9 : 7; }  // two entries per row (row-major)
				else            { $trows = $n;                 $colspan = $show_room ? 4 : 3; }  // one entry per row
				$room_col = $show_room ? '<col class="'.($cols == 2 ? 'c2-room' : 'c-room').'">' : '';
				$room_th  = $show_room ? '<th>Room</th>' : '';
				// Page break before the first batch of each category; batches within a
				// category flow together (must not split across pages - see CSS).
				$out .= '<div class="cl-batch'.((!$first && $cat_first) ? ' cl-break' : '').'">';
				$first = false; $cat_first = false;
				$out .= '<table cellspacing="0" class="table-cell-list'.($cols == 2 ? ' cl-2col' : '').($show_room ? '' : ' cl-noroom').'">';
				if ($cols == 2)
					$out .= '<colgroup><col class="c2-idx"><col class="c2-name">'.$room_col.'<col class="c2-cell"><col class="c2-gap"><col class="c2-idx"><col class="c2-name">'.$room_col.'<col class="c2-cell"></colgroup>';
				else
					$out .= '<colgroup><col class="c-idx"><col class="c-name">'.$room_col.'<col class="c-cell"></colgroup>';
				$out .= '<thead><tr><th colspan="'.$colspan.'" class="cl-batch-title">'.$label.'</th></tr>';
				if ($cols == 2)
					$out .= '<tr><th class="cl-idx">#</th><th>Name</th>'.$room_th.'<th>'.$noun.'</th><th class="cl-gap">&nbsp;</th><th class="cl-idx">#</th><th>Name</th>'.$room_th.'<th>'.$noun.'</th></tr>';
				else
					$out .= '<tr><th class="cl-idx">#</th><th>Name</th>'.$room_th.'<th>'.$noun.'</th></tr>';
				$out .= '</thead><tbody>';
				for ($a = 0; $a < $trows; $a++)
				{
					if ($cols == 2)
						$out .= '<tr>'.dh_cell_list_pair($seat_data, $keys, 2 * $a, 'val', $fix_title, $show_room).'<td class="cl-gap">&nbsp;</td>'.dh_cell_list_pair($seat_data, $keys, 2 * $a + 1, 'val', $fix_title, $show_room).'</tr>';
					else
						$out .= '<tr>'.dh_cell_list_pair($seat_data, $keys, $a, 'val', $fix_title, $show_room).'</tr>';
				}
				$out .= '</tbody></table>';
				$out .= '</div>';
			}
		}
		}
	}
	if ($part !== '' && $first)                    // the chosen part has nobody in it
		$out .= '<p class="cl-empty">'.($part === 'old' ? t('No old students in this list.') : t('No new students in this list.')).'</p>';
	$out .= '</div>';                              // .main-div
	$out .= '</td></tr></tbody></table>';          // .cl-doc outer running-header table
	$out .= '</html>';

	if ($pdf <> '')
		create_pdf_from_html($out, $pdf);
	else
	{
		print $out;
		exit;
	}
}

/* Thin wrappers over dh_alloc_list() - keep the resource-specific entry points. */
function dh_cell_list($centre, $course, $debug = 0, $pdf = '', $mode = 'main')
{
	return dh_alloc_list($centre, $course, 'cell', $mode, $debug, $pdf);
}

/* Cells now use the shared allocation engine (same code as dining). Thin
   wrapper over dh_alloc_run() with the 'cell' descriptor; the old hand-rolled
   allocator is kept as _dh_generate_cell_list_legacy() for the parity test. */
function generate_cell_list($centre, $course)
{
	module_load_include('inc', 'dh_manageapp', 'inc/allocate');
	return dh_alloc_run($centre, $course, dh_alloc_descriptor('cell'), 'main');
}

/* Group-wise cell allocation (mirrors generate_group_dining_list): writes
   aa_group_cell from per-group [MALE_n]/[FEMALE_n] cell sections, falling back
   to the default MALE/FEMALE range for groups without their own. */
function generate_group_cell_list($centre, $course)
{
	module_load_include('inc', 'dh_manageapp', 'inc/allocate');
	return dh_alloc_run($centre, $course, dh_alloc_descriptor('cell'), 'group');
}

function _dh_generate_cell_list_legacy($centre, $course)
{
	$settings = db_query("select cs_cells_config from dh_center_setting where cs_center=$centre")->fetchAssoc();

	$ini = array();
	if ($settings['cs_cells_config'] <> '')
		$ini = parse_ini_string($settings['cs_cells_config'], true, INI_SCANNER_RAW);
	
	$gender = array('MALE', 'FEMALE');
	$types = array('Reserved', 'Cells', 'Old', 'New');
	foreach ($types as $v) {
		$cell_alloc[$v]['MALE'] = array();
		$cell_alloc[$v]['FEMALE'] = array();
	}

	foreach($gender as $g)
	{
		foreach( $types as $t )
		{
			if ( isset($ini[$g][$t]) && ($ini[$g][$t] <> '') )
			{
				$temp = explode(",", $ini[$g][$t]);
				foreach( $temp as $v )
				{
					$temp2 = explode("-",trim($v));
					if (count($temp2) > 1)
					{
						for($i=preg_replace("/[A-Za-z-]/", "", $temp2[0]); $i<=preg_replace("/[A-Za-z-]/", "", $temp2[1]); $i++)
							$cell_alloc[$t][$g][] = preg_replace("/[0-9]/", "", $temp2[0]).$i;
					}
					else
						$cell_alloc[$t][$g][] = $temp2[0];
				}
			}
		}
	}

	$q = "select a_id, aa_id, a_gender, a_old,  concat(a_f_name, ' ',a_m_name, ' ',a_l_name) as 'Full Name', TIMESTAMPDIFF( YEAR, a_dob, CURDATE() ) as 'Age', a_conf_no , ac_teen, ac_10d, ac_stp, ac_spl, ac_20d, ac_30d, ac_45d, ac_60d, ac_tsc, ac_teacher, aa_group, aa_cell, aa_cell_fixed from dh_applicant left join dh_applicant_course on a_id=ac_applicant left join dh_applicant_attended on a_id=aa_applicant left join dh_teacher on (ac_teacher_code = CONCAT(t_code, '-', t_gender)) where a_course='$course' and a_attended=1  and a_type='Student' order by a_gender, IFNULL(ac_teacher,0) desc, IFNULL(t_seniority,0) desc, IFNULL(t_year_appointed,".date("Y").") , IFNULL(ac_60d,0) desc, IFNULL(ac_45d,0) desc, IFNULL(ac_30d,0) desc, IFNULL(ac_20d,0) desc, IFNULL(ac_tsc,0) desc, IFNULL(ac_spl,0) desc, IFNULL(ac_stp,0) desc, IFNULL(ac_10d,0) desc, IFNULL(ac_teen,0) desc, TIMESTAMPDIFF( YEAR, a_dob, CURDATE() ) desc, a_id";
	$result = db_query($q);
	$data['MALE']['old'] = $data['MALE']['new'] = $data['FEMALE']['old'] = $data['FEMALE']['new'] = array();
	$reserved['Reserved-old']['MALE'] = $reserved['Reserved-new']['MALE'] = $reserved['Reserved-old']['FEMALE'] = $reserved['Reserved-new']['FEMALE'] = array();
	while($r = $result->fetchAssoc())
	{
		$data[strtoupper($r['a_gender']) == 'M'?'MALE':'FEMALE'][$r['a_old']?'old':'new'][] = $r;
		/* A cell reserved with no cell number is meaningless, and it used to hang
		   the allocation loops below: the blank lands in Reserved, and once $c
		   runs past the end of Cells the lookup yields NULL, which loosely
		   equals '' - so the while() never exits. Skip blanks. */
		if ($r['aa_cell_fixed'] && trim($r['aa_cell']) !== '')
		{
			$cell_alloc['Reserved'][$r['a_gender'] == 'M'?'MALE':'FEMALE'][] = $r['aa_cell'];
			$reserved['Reserved-'.($r['a_old']?'old':'new')][$r['a_gender'] == 'M'?'MALE':'FEMALE'][] = $r['aa_cell'];
		}
	}

	/* Remove reserved cells from the list */

	foreach( $gender as $g )
	{
		//$cell_alloc['Old'][$g] = $reserved['Reserved-old'][$g];
		//$cell_alloc['New'][$g] = $reserved['Reserved-new'][$g];
		if ( count($cell_alloc['Cells'][$g] ) > 0 )
		{
			/* Cells are given, so we fill up from old to new, no reservation for old/new separately */
			$c = 0;
			for($i=0; $i<count($data[$g]['old']) - count($reserved['Reserved-old'][$g]); $i++ )
			{
				if ( !in_array($cell_alloc['Cells'][$g][$c], array_values($cell_alloc['Reserved'][$g]) ) )
				{
					if ( $cell_alloc['Cells'][$g][$c] <> '' )
						$cell_alloc['Old'][$g][] = $cell_alloc['Cells'][$g][$c++];
				}
				else
				{
					/* $c < count() guard: past the last cell the lookup is NULL, and
					   NULL == '' loosely, so without it this loop never exits. */
					while( $c < count($cell_alloc['Cells'][$g])
					       && in_array($cell_alloc['Cells'][$g][$c], array_values($cell_alloc['Reserved'][$g]) ) )
						$c++;
					if ( $cell_alloc['Cells'][$g][$c] <> '' )
						$cell_alloc['Old'][$g][] = $cell_alloc['Cells'][$g][$c++];
				}
			}
			/* Now fill up new */
			for( ; $i<count($cell_alloc['Cells'][$g]); $i++ )
			{
				if ( !in_array($cell_alloc['Cells'][$g][$c], array_values($cell_alloc['Reserved'][$g]) ) )
				{
					if ( $cell_alloc['Cells'][$g][$c] <> '' )
						$cell_alloc['New'][$g][] = $cell_alloc['Cells'][$g][$c++];					
				}
				else
				{
					/* same guard as the 'old' loop above */
					while( $c < count($cell_alloc['Cells'][$g])
					       && in_array($cell_alloc['Cells'][$g][$c], array_values($cell_alloc['Reserved'][$g]) )  )
						$c++;
					if ( $cell_alloc['Cells'][$g][$c] <> '' )
						$cell_alloc['New'][$g][] = $cell_alloc['Cells'][$g][$c++];
				}
			}
		}
		else
		{
			for($i=0; $i<count($cell_alloc['Old'][$g]) ; $i++ )
			{
				if ( in_array($cell_alloc['Old'][$g][$i], $cell_alloc['Reserved'][$g]) )
					unset($cell_alloc['Old'][$g][$i]);
			}
			for($i=0; $i<count($cell_alloc['New'][$g]); $i++ )
			{
				if ( in_array($cell_alloc['New'][$g][$i], $cell_alloc['Reserved'][$g]) )
					unset($cell_alloc['New'][$g][$i]);
			}
		}	
	}

	if ( isset($_REQUEST['d']) && ($_REQUEST['d'] == 1))
	{
		print_r($cell_alloc);		
	}
	//exit;

	$cells[0]['MALE'] = $cells[0]['FEMALE'] = array();
	$batch_size['MALE'] = $batch_size['FEMALE'] = 0;

	/* Auto Allocate cells */

	foreach( $gender as $g )
	{
		$batch_size[$g] = count($cell_alloc['Old'][$g]); 
		$batch = 0; $count = 0;
		$keys = array_keys($cell_alloc['Old'][$g]);
		foreach($data[$g]['old'] as $r)
		{
			// Only roll into a new batch when cells exist; batch_size 0 (no cells for
			// this group) would otherwise start a fresh batch on every student.
			if ( $batch_size[$g] > 0 && $count >= $batch_size[$g] )
			{
				$batch++; $count= 0;
			}
			if ($r['aa_cell_fixed'])
			{
				$cells[$batch][$g][$r['aa_cell']] = $r['Full Name']." - ".$r['a_old'];
				continue;
			}
			$cells[$batch][$g][$cell_alloc['Old'][$g][$keys[$count]]] = $r['Full Name']." - ".$r['a_old'];
			db_update('dh_applicant_attended')->fields(array('aa_cell_batch' => $batch, 'aa_cell' => $cell_alloc['Old'][$g][$keys[$count]]))->condition('aa_id', $r['aa_id'])->execute();
			$count++;
		}
		if ( isset($_REQUEST['d']) && ($_REQUEST['d'] == 1) )
		{
			print "Batch size - ".$batch_size[$g]."<br>"."Batch - $batch<br>";

		}

		/* Now we create batches for new students, so even if there are more students than no of cells, we split them into batches */
		$batch_size[$g] = count($cell_alloc['New'][$g]); //$total[$g] - count($reserved[$g]) - count($cells[0][$g]);
		//$last_cell[$g] = $cell_no[$g];
		$batch = 0; $count = 0;

		$keys = array_keys($cell_alloc['New'][$g]);
		foreach($data[$g]['new'] as $r)
		{
			// Only roll into a new batch when cells exist; batch_size 0 (no cells for
			// this group) would otherwise start a fresh batch on every student.
			if ( $batch_size[$g] > 0 && $count >= $batch_size[$g] )
			{
				$batch++; $count= 0;
			}
			if ($r['aa_cell_fixed'])
			{
				$cells[$batch][$g][$r['aa_cell']] = $r['Full Name']." - ".$r['a_old'];
				continue;
			}			
			$cells[$batch][$g][$cell_alloc['New'][$g][$keys[$count]]] = $r['Full Name']." - ".$r['a_old'];
			db_update('dh_applicant_attended')->fields(array('aa_cell_batch' => $batch, 'aa_cell' => $cell_alloc['New'][$g][$keys[$count]] ))->condition('aa_id', $r['aa_id'])->execute();
			$count++;
		}

	}
	return $cells;
}

/* Dining list display - reuses cell-list.css (cl-* classes) for identical print
   behaviour, but shows one dining seat per attendee (no cell batches). $mode:
   'default' shows aa_dining, 'group' shows aa_group_dining. */
function dh_dining_list($centre, $course, $mode = 'default', $pdf = '')
{
	return dh_alloc_list($centre, $course, 'dining', $mode, 0, $pdf);
}

/* ------------------------------------------------------------------------- *
 * Dining seat allocation.
 *
 * Re-based onto the unified resource-allocation engine (allocate.inc). Two
 * independent plans share the engine, writing different columns:
 *   generate_dining_list()       -> aa_dining        (default [MALE]/[FEMALE] ranges)
 *   generate_group_dining_list() -> aa_group_dining  (per-group [GENDER_n], fallback [GENDER])
 * See docs/superpowers/specs/2026-09-13-unified-allocation-engine-design.md.
 * ------------------------------------------------------------------------- */

function generate_dining_list($centre, $course) {
	return dh_alloc_run($centre, $course, dh_alloc_descriptor('dining'), 'default');
}
function generate_group_dining_list($centre, $course) {
	return dh_alloc_run($centre, $course, dh_alloc_descriptor('dining'), 'group');
}

function dh_laundry_list($centre, $course)
{
	$BASE_COLUMN = 'A';
	$BASE_ROW = 16;
	$q = "select a_id, a_gender, a_old,  concat(a_f_name, ' ',a_m_name, ' ',a_l_name) as 'Full Name', TIMESTAMPDIFF( YEAR, a_dob, CURDATE() ) as 'Age', a_conf_no , ac_teen, ac_10d, ac_stp, ac_spl, ac_20d, ac_30d, ac_45d, ac_60d, ac_tsc, ac_teacher, aa_group, aa_cell, aa_cell_fixed, aa_laundry, aa_section, aa_acco from dh_applicant left join dh_applicant_course on a_id=ac_applicant left join dh_applicant_attended on a_id=aa_applicant where a_course='$course' and a_attended=1 order by a_gender, a_type, (aa_laundry*1) asc";
	$res = db_query($q);

	$template = drupal_get_path('module', 'dh_manageapp').'/templates/laundry-template.xls';
	$spreadsheet = \PhpOffice\PhpSpreadsheet\IOFactory::load($template);
	$sheet['M'] = $spreadsheet->getSheetByName('Male'); //$spreadsheet->getActiveSheet();
	$sheet['F'] = $spreadsheet->getSheetByName('Female'); //$spreadsheet->getActiveSheet();

	$m = 0; $f = 0; $i['M'] = $i['F'] = $BASE_ROW;
	while( $r = $res->fetchAssoc())
	{
		if ( $r['aa_laundry'] == '')
			continue;

		 $sheet[$r['a_gender']]->getCell('A'.$i[$r['a_gender']])->setValue( $r['aa_laundry'] );
		 $sheet[$r['a_gender']]->getCell('B'.$i[$r['a_gender']])->setValue( $r['Full Name'].' ('.$r['aa_section'].'-'.$r['aa_acco'].')' );
		 $i[$r['a_gender']]++;
	}

//	$worksheet->getCell('A1')->setValue('John');
//	$worksheet->getCell('A2')->setValue('Smith');

	$writer = \PhpOffice\PhpSpreadsheet\IOFactory::createWriter($spreadsheet, 'Xls');
	$tmpfile = tempnam(sys_get_temp_dir(), gethostname()).'.xls';
	$writer->save($tmpfile);

	$course_name = db_query("select c_name from dh_course where c_id=$course")->fetchField();
	$temp = explode("/", $course_name);


	$filename = dh_course_file_basename($centre, $course, 'laundry').'.xls';
	header("Content-Type:   application/vnd.ms-excel; charset=utf-8");
	header("Content-Disposition: attachment; filename=$filename");  //File name extension was wrong
	header("Expires: 0");
	header("Cache-Control: must-revalidate, post-check=0, pre-check=0");
	header("Cache-Control: private",false);
    header('Pragma: public');
    header('Content-Length: ' . filesize($tmpfile));
    ob_clean();
    flush();
    readfile($tmpfile);
    unlink($tmpfile);
	exit;
}


function dh_valuable_list($centre, $course)
{
	$BASE_COLUMN = 'A';
	$BASE_ROW = 2;
	$ROWS_PER_PAGE = 10;
	$q = "select a_id, a_gender, a_old,  concat(a_f_name, ' ',a_m_name, ' ',a_l_name) as 'Full Name', TIMESTAMPDIFF( YEAR, a_dob, CURDATE() ) as 'Age', a_conf_no , ac_teen, ac_10d, ac_stp, ac_spl, ac_20d, ac_30d, ac_45d, ac_60d, ac_tsc, ac_teacher, aa_group, aa_cell, aa_cell_fixed, aa_laundry, aa_valuable, aa_section, aa_acco from dh_applicant left join dh_applicant_course on a_id=ac_applicant left join dh_applicant_attended on a_id=aa_applicant where a_course='$course' and a_attended=1
    order by a_gender, (aa_valuable * 1) asc";
	$res = db_query($q);

	$template = drupal_get_path('module', 'dh_manageapp').'/templates/valuable-template.xls';
	$spreadsheet = \PhpOffice\PhpSpreadsheet\IOFactory::load($template);
	$sheet['M'] = $spreadsheet->getSheetByName('Male'); //$spreadsheet->getActiveSheet();
	$sheet['F'] = $spreadsheet->getSheetByName('Female'); //$spreadsheet->getActiveSheet();

	$m = 0; $f = 0; $i['M'] = $i['F'] = $BASE_ROW;
	$token = 'A'; $name = 'B'; $c = 0; $old = 'F';
	while( $r = $res->fetchAssoc())
	{
		if ( $r['aa_valuable'] == '')
			continue;
		if ( $r['a_gender'] <> $old )
		{
			$c = 0;
			$old = 'M';		
			$token = 'A'; $name = 'B';	
		}
		if ( ($c++ % 2) == 0 )
		{
			$i[$r['a_gender']]++;
		}
			
		$sheet[$r['a_gender']]->getCell($token.$i[$r['a_gender']])->setValue( $r['aa_valuable'] );
		$sheet[$r['a_gender']]->getCell($name.$i[$r['a_gender']])->setValue( $r['Full Name'].' ('.$r['aa_section'].'-'.$r['aa_acco'].')' );
		if ($token == 'A') $token = 'E'; else $token = 'A';
		if ($name == 'B') $name = 'F'; else $name = 'B';

	}
//	drupal_set_message(print_r($i, true));
//	$worksheet->getCell('A1')->setValue('John');
//	$worksheet->getCell('A2')->setValue('Smith');

	$writer = \PhpOffice\PhpSpreadsheet\IOFactory::createWriter($spreadsheet, 'Xls');
	$tmpfile = tempnam(sys_get_temp_dir(), gethostname()).'.xls';	
	$writer->save($tmpfile);

	$course_name = db_query("select c_name from dh_course where c_id=$course")->fetchField();
	$temp = explode("/", $course_name);


	$filename = dh_course_file_basename($centre, $course, 'valuable').'.xls';
	header("Content-Type:   application/vnd.ms-excel; charset=utf-8");
	header("Content-Disposition: attachment; filename=$filename");  //File name extension was wrong
	header("Expires: 0");
	header("Cache-Control: must-revalidate, post-check=0, pre-check=0");
	header("Cache-Control: private",false);
    header('Pragma: public');
    header('Content-Length: ' . filesize($tmpfile));
    ob_clean();
    flush();
    readfile($tmpfile);
    unlink($tmpfile);

	exit;
}


function dh_student_chit($centre, $course, $seating)
{
	global $base_url;
	$alpha = db_query("select cs_seat_naming_conv from dh_center_setting where cs_center=$centre")->fetchField();
	$BLOCKS_PER_PAGE = variable_get('student_chit_rows_per_page', '18');
	$gender = array('M', 'F');
	$data = array('M' => array(), 'F' => array());
	$course_name = db_query("select c_name from dh_course where c_id=$course")->fetchField();

	// Cell and Seat columns follow the course's plan (Main/Group), set on the course page.
	module_load_include('inc', 'dh_manageapp', 'inc/allocate');
	$cp = is_array($course) ? reset($course) : $course;
	$cellcol = (dh_course_plan($cp, 'cell') === 'group') ? 'aa_group_cell' : 'aa_cell';
	$cellfix = (dh_course_plan($cp, 'cell') === 'group') ? 'aa_group_cell_fixed' : 'aa_cell_fixed';
	$sgrp = (dh_course_plan($cp, 'seat') === 'group');
	$seatlbl = $sgrp ? 'aa_group_seat' : 'aa_seat';
	$seatrow = $sgrp ? 'aa_group_seat_row' : 'aa_seat_row';
	$seatcol = $sgrp ? 'aa_group_seat_col' : 'aa_seat_col';
	$diningcol = (dh_course_plan($cp, 'dining') === 'group') ? 'aa_group_dining' : 'aa_dining';
	// Only offer the dining line/toggle for centres that actually assign dining seats.
	$hasdining = (int) db_query("select cs_has_dining from dh_center_setting where cs_center=$centre")->fetchField();

  // Always split into Gender > Group sections (like the teacher list): order by
  // gender then group; within a group by name, or by seat in sitting-plan order.
  $orderby = " order by a_gender, aa_group, a_f_name, a_l_name ";
  if($seating)
    $orderby = " order by a_gender, aa_group, aa_chowky_chair desc, $seatrow asc, $seatcol asc ";

	$q = "select a_id, aa_id, a_gender, a_old,  a_f_name, a_m_name, a_l_name, a_conf_no , aa_group, $cellcol as aa_cell, $cellfix as aa_cell_fixed, aa_cell_batch, $diningcol as aa_dining, CONCAT(aa_section,'-', aa_acco) as 'AccoNo', $seatcol as aa_seat_col, $seatrow as aa_seat_row, $seatlbl as aa_seat, aa_chowky, aa_chair, GREATEST(aa_chowky, aa_chair) as aa_chowky_chair, aa_backrest, aa_seat_aid from dh_applicant left join dh_applicant_course on a_id=ac_applicant left join dh_applicant_attended on a_id=aa_applicant where a_course='$course' and a_attended=1  and a_type='Student' $orderby";
	//ac_teacher desc, ac_60d desc, ac_45d desc, ac_30d desc, ac_20d desc, ac_tsc desc, ac_spl desc,ac_stp desc, ac_10d desc, TIMESTAMPDIFF( YEAR, a_dob, CURDATE() )  desc,
	$result = db_query($q);
	while($r = $result->fetchAssoc())
	{
		$data[strtoupper($r['a_gender'])][$r['aa_group']][] = $r;
	}
	$max_cols = array('M' => array(), 'F' => array());
	$q = "SELECT a_gender, $seatrow as aa_seat_row, count(aa_id) as c FROM `dh_applicant_attended` aa left join dh_applicant a on (aa.aa_applicant=a.a_id) WHERE a.a_course = '$course' and a.a_attended=1 and aa.aa_chowky=0 and a.a_type='Student' group by a_gender, $seatrow";
	$result = db_query($q);
	while($r = $result->fetchAssoc())
	{
		$max_cols[strtoupper($r['a_gender'])][$r['aa_seat_row']]  = $r['c'];
	}
	$dl_name = dh_course_file_basename($centre, $course, 'student-chit');
	$out = '<html><head><title>'.$dl_name.'</title>';
	$out .= '<style>@import url("'.$base_url.'/sites/all/modules/dh_manageapp/css/student-chit.css?v='.filemtime(drupal_get_path("module", "dh_manageapp")."/css/student-chit.css").'");</style>';
	$out .= '</head><body>';
  $student_chit_as_seating = $base_url."/student-chit/$centre/$course?seating=1";
  $out .= '<div class="sc-bar no-print">'.
    '<a href="'.$base_url.'/course/'.$centre.'/'.$course.'">&#8592; Back to Course page</a>'.
    ' &nbsp;&bull;&nbsp; <a href="#" onclick="window.print();return false;">Print</a>'.
    ' &nbsp;&bull;&nbsp; <a href="'.$student_chit_as_seating.'">In sitting-plan order</a>'.
    ' &nbsp;&bull;&nbsp; <span class="sc-show">Show:</span>'.
    '<label class="sc-tog"><input type="checkbox" class="sc-toggle" data-t="seat" checked> Seat</label>'.
    '<label class="sc-tog"><input type="checkbox" class="sc-toggle" data-t="cell" checked> Cell</label>'.
    ($hasdining ? '<label class="sc-tog"><input type="checkbox" class="sc-toggle" data-t="dining" checked> Dining</label>' : '').
    '</div>';
	$genlabel = array('M' => 'Male', 'F' => 'Female');
	$first_section = true;
	foreach( $gender as $g )
	{
		if (empty($data[$g])) continue;
		$groups = $data[$g];
		ksort($groups, SORT_NUMERIC);                 // Group 1, 2, 3 ... (blank/0 first)
		foreach ($groups as $grp => $rows)
		{
			if (empty($rows)) continue;
			$grplabel = ($grp === '' || $grp === null || (int)$grp === 0) ? 'No Group' : 'Group '.$grp.check_plain(dh_halls_tail($cp, $grp, 'name'));
			$sec_head = '<div class="header-day0"><div align="center" class="title"><b>Student Chit</b></div>'.
				'<div align="center" class="title-head">'.$course_name.' / '.$genlabel[$g].' &ndash; '.$grplabel.'</div></div>';
			if (!$first_section) $out .= '<div class="footer"></div><br>';   // each Gender/Group section starts a new page
			$first_section = false;
			$out .= $sec_head.'<div class="main-div">';
			$count = 1;
			foreach ($rows as $r)
			{
				if ( !isset($r['a_f_name']) ) continue;
				if ($count > $BLOCKS_PER_PAGE)
				{
					$count = 1;
					$out .= '</div><div class="footer"></div><br><div class="main-div">';   // page break within a big group; one title per section (printed, then cut)
				}
				$seat_type = 'Seat';
				if ($alpha)
					$r['SeatNo'] = dh_seat_label($r['aa_seat_col'], $r['aa_seat_row'], $alpha);
				else
				{
					$offset = 0;
					if ($r['aa_seat_row'])
						for ($j=0; $j<$r['aa_seat_row']; $j++) $offset += $max_cols[$g][$j];
					$offset += $r['aa_seat_col'] + 1;
					$r['SeatNo'] = $offset;
				}
				if ($r['aa_chowky']) $r['SeatNo'] = 'CW-'.($r['aa_seat_row']+1);
				if ($r['aa_chair'])  $r['SeatNo'] = 'CH-'.($r['aa_seat_row']+1);
				if ($r['aa_chowky']) $seat_type = 'Chowky';
				elseif ($r['aa_chair']) $seat_type = 'Chair';
				// Backrest is a "BR" pill after the seat (as in the teacher/manager lists), not a label.
				$br_flag = $r['aa_backrest'] ? '<span class="sc-flag" title="Backrest">BR</span>' : '';

				$oldnew = $r['a_old'] ? ' (O)' : '';
				$dining_cell = $hasdining ? '<div class="sc-cell dining"><span class="sc-lbl">Dining</span><span class="sc-val">'.$r['aa_dining'].'</span></div>' : '';
				$out .= '<div class="table-student-chit">'.
					'<div class="sc-row sc-top">'.
						'<div class="sc-cell seat"><span class="sc-lbl">'.$seat_type.'</span><span class="sc-val">'.$r['aa_seat'].dh_seat_aid_pill($r, 'sc-flag').$br_flag.'</span></div>'.
						'<div class="sc-cell room"><span class="sc-lbl">Room</span><span class="sc-val">'.$r['AccoNo'].'</span></div>'.
					'</div>'.
					'<div class="name"><span>'.implode(' ', array_filter(array(trim($r['a_f_name']), trim($r['a_m_name'])), 'strlen')).'<br>'.$r['a_l_name'].$oldnew.'</span></div>'.
					'<div class="sc-row sc-bot">'.
						'<div class="sc-cell cell"><span class="sc-lbl">Cell</span><span class="sc-val">'.$r['aa_cell'].'</span></div>'.
						$dining_cell.
					'</div>'.
					'</div>';
				$count++;
			}
			$out .= '</div>';
		}
	}
	$out .= '</body></html>';
  $out .= '
    <script src="https://code.jquery.com/jquery-1.12.4.js"></script>
    <script>
    (function ($) {
    $(document).ready(function(){

      // Show/hide Seat / Cell / Dining via a body class (reversible, print-safe).
      $(document).on("change", ".sc-toggle", function(){
          $("body").toggleClass("hide-" + $(this).data("t"), !this.checked);
      });

    });
    })(jQuery);
    </script>
    ';
	print $out;
	exit;
}


function dh_checking_slip($centre, $course, $seating)
{
  global $base_url;
  $alpha = db_query("select cs_seat_naming_conv from dh_center_setting where cs_center=$centre")->fetchField();
  $BLOCKS_PER_PAGE = variable_get('checking_slip_per_page', '6');
  $gender = array('M', 'F');
  $data = array('M' => array(), 'F' => array());
  $course_name = db_query("select c_name from dh_course where c_id=$course")->fetchField();

  // Cell and Seat columns follow the course's plan (Main/Group), set on the course page.
  module_load_include('inc', 'dh_manageapp', 'inc/allocate');
  $cp = is_array($course) ? reset($course) : $course;
  $cellcol = (dh_course_plan($cp, 'cell') === 'group') ? 'aa_group_cell' : 'aa_cell';
  $cellfix = (dh_course_plan($cp, 'cell') === 'group') ? 'aa_group_cell_fixed' : 'aa_cell_fixed';
  $sgrp = (dh_course_plan($cp, 'seat') === 'group');
  $seatlbl = $sgrp ? 'aa_group_seat' : 'aa_seat';
  $seatrow = $sgrp ? 'aa_group_seat_row' : 'aa_seat_row';
  $seatcol = $sgrp ? 'aa_group_seat_col' : 'aa_seat_col';
  $diningcol = (dh_course_plan($cp, 'dining') === 'group') ? 'aa_group_dining' : 'aa_dining';
  // Only offer the dining line/toggle for centres that actually assign dining seats.
  $hasdining = (int) db_query("select cs_has_dining from dh_center_setting where cs_center=$centre")->fetchField();

  // Always split into Gender > Group sections (like the teacher list): order by
  // gender then group; within a group by name, or by seat in sitting-plan order.
  $orderby = " order by a_gender, aa_group, a_f_name, a_l_name ";
  if($seating)
    $orderby = " order by a_gender, aa_group, aa_chowky_chair desc, $seatrow asc, $seatcol asc ";

  $q = "select a_id, aa_id, a_gender, a_old,  a_f_name, a_m_name, a_l_name, a_conf_no , aa_group, $cellcol as aa_cell, $cellfix as aa_cell_fixed, aa_cell_batch, $diningcol as aa_dining, CONCAT(aa_section,'-', aa_acco) as 'AccoNo', $seatcol as aa_seat_col, $seatrow as aa_seat_row, $seatlbl as aa_seat, aa_chowky, aa_chair, GREATEST(aa_chowky, aa_chair) as aa_chowky_chair, aa_backrest, aa_seat_aid from dh_applicant left join dh_applicant_course on a_id=ac_applicant left join dh_applicant_attended on a_id=aa_applicant where a_course='$course' and a_attended=1  and a_type='Student' $orderby";
  //ac_teacher desc, ac_60d desc, ac_45d desc, ac_30d desc, ac_20d desc, ac_tsc desc, ac_spl desc,ac_stp desc, ac_10d desc, TIMESTAMPDIFF( YEAR, a_dob, CURDATE() )  desc,
  $result = db_query($q);
  while($r = $result->fetchAssoc())
  {
    $data[strtoupper($r['a_gender'])][$r['aa_group']][] = $r;
  }
  $max_cols = array('M' => array(), 'F' => array());
  $q = "SELECT a_gender, $seatrow as aa_seat_row, count(aa_id) as c FROM `dh_applicant_attended` aa left join dh_applicant a on (aa.aa_applicant=a.a_id) WHERE a.a_course = '$course' and a.a_attended=1 and aa.aa_chowky=0 and a.a_type='Student' group by a_gender, $seatrow";
  $result = db_query($q);
  while($r = $result->fetchAssoc())
  {
    $max_cols[strtoupper($r['a_gender'])][$r['aa_seat_row']]  = $r['c'];
  }
  $dl_name = dh_course_file_basename($centre, $course, 'checking-slip');
  $out = '<html><head><title>'.$dl_name.'</title>';
  $out .= '<style>@import url("'.$base_url.'/sites/all/modules/dh_manageapp/css/checking-slip.css?v='.filemtime(drupal_get_path("module", "dh_manageapp")."/css/checking-slip.css").'");</style>';
  $out .= '</head><body>';
  $student_chit_as_seating = $base_url."/checking-slip/$centre/$course?seating=1";
  $out .= '<div class="sc-bar no-print">'.
    '<a href="'.$base_url.'/course/'.$centre.'/'.$course.'">&#8592; Back to Course page</a>'.
    ' &nbsp;&bull;&nbsp; <a href="#" onclick="window.print();return false;">Print</a>'.
    ' &nbsp;&bull;&nbsp; <a href="'.$student_chit_as_seating.'">In sitting-plan order</a>'.
    ' &nbsp;&bull;&nbsp; <span class="sc-show">Show:</span>'.
    '<label class="sc-tog"><input type="checkbox" class="sc-toggle" data-t="seat" checked> Seat</label>'.
    '<label class="sc-tog"><input type="checkbox" class="sc-toggle" data-t="cell" checked> Cell</label>'.
    ($hasdining ? '<label class="sc-tog"><input type="checkbox" class="sc-toggle" data-t="dining" checked> Dining</label>' : '').
    '</div>';
  // Fill the blank "meet at ____" location on every slip with the typed text.
  $out .= '<div class="cs-replace no-print">'.
    '<span class="cs-replace-title">Meeting location:</span>'.
    '<label>English <input type="text" id="eng-place-txt" placeholder="e.g. Dhamma Hall"></label>'.
    '<label>Hindi <input type="text" id="hin-place-txt" placeholder="&#2313;&#2342;&#2366;. &#2343;&#2350;&#2381;&#2350;&#2366; &#2361;&#2377;&#2354;"></label>'.
    '<button type="button" class="replace-text">Fill in location</button>'.
    '</div>';
  $genlabel = array('M' => 'Male', 'F' => 'Female');
  $first_section = true;
  foreach( $gender as $g )
  {
    if (empty($data[$g])) continue;
    $groups = $data[$g];
    ksort($groups, SORT_NUMERIC);                 // Group 1, 2, 3 ... (blank/0 first)
    foreach ($groups as $grp => $rows)
    {
      if (empty($rows)) continue;
      $grplabel = ($grp === '' || $grp === null || (int)$grp === 0) ? 'No Group' : 'Group '.$grp.check_plain(dh_halls_tail($cp, $grp, 'name'));
      $sec_head = '<div class="header-day0"><div align="center" class="title"><b>Checking Slip</b></div>'.
        '<div align="center" class="title-head">'.$course_name.' / '.$genlabel[$g].' &ndash; '.$grplabel.'</div></div>';
      if (!$first_section) $out .= '<div class="footer"></div><br>';   // each Gender/Group section starts a new page
      $first_section = false;
      $out .= $sec_head.'<div class="main-div">';
      $count = 1;
      foreach ($rows as $r)
      {
        if ( !isset($r['a_f_name']) ) continue;
        if ($count > $BLOCKS_PER_PAGE)
        {
          $count = 1;
          $out .= '</div><div class="footer"></div><br><div class="main-div">';   // page break within a big group; one title per section (printed, then cut)
        }
        $seat_type = 'Seat';
        if ($alpha)
          $r['SeatNo'] = dh_seat_label($r['aa_seat_col'], $r['aa_seat_row'], $alpha);
        else
        {
          $offset = 0;
          if ($r['aa_seat_row'])
            for ($j=0; $j<$r['aa_seat_row']; $j++) $offset += $max_cols[$g][$j];
          $offset += $r['aa_seat_col'] + 1;
          $r['SeatNo'] = $offset;
        }
        if ($r['aa_chowky']) $r['SeatNo'] = 'CW-'.($r['aa_seat_row']+1);
        if ($r['aa_chair'])  $r['SeatNo'] = 'CH-'.($r['aa_seat_row']+1);
        if ($r['aa_chowky']) $seat_type = 'Chowky';
        elseif ($r['aa_chair']) $seat_type = 'Chair';
        // Backrest is a "BR" pill after the seat (as in the teacher/manager lists), not a label.
        $br_flag = $r['aa_backrest'] ? '<span class="cs-flag" title="Backrest">BR</span>' : '';

        $oldnew = $r['a_old'] ? ' (O)' : '';
        $dining_cs = $hasdining ? '<span class="dining">Dining: '.$r['aa_dining'].'</span>' : '';
        $out .= '<div class="table-student-chit">'.
          '<div class="name">'.mb_substr(implode(' ', array_filter(array(trim($r['a_f_name']), trim($r['a_m_name']), trim($r['a_l_name'])), 'strlen')), 0, 25).$oldnew.'</div>'.
          '<div class="cs-row"><span class="seat">'.$seat_type.': '.$r['aa_seat'].dh_seat_aid_pill($r, 'cs-flag').$br_flag.'</span>'.$dining_cs.'</div>'.
          '<div class="cs-row"><span class="room">Room: '.$r['AccoNo'].'</span><span class="cell">Cell: '.$r['aa_cell'].'</span></div>'.
          '<div class="linebreak"><hr></div>
          <div class="message-english">Kindly meet the teacher TODAY at _______ AM/PM at Teacher\'sRoom / InterviewRoom / DhammaHall / MiniHall / <span class="eng-place">_____________ </span>, bring this note with you. Be Happy.</div>
          <div class="message-hindi">कृपया आचार्य / आचार्या से भेंट के लिये आज सुबह / दोपहर _______ बजे आचार्यनिवास / मुलाकातकक्ष / धम्माहॉल / मिनीहॉल / <span class="hin-place">_____________</span> में जायें, यह परची अपने साथ में लायें | मंगल हो | </div>
          </div>';
        $count++;
      }
      $out .= '</div>';
    }
  }
  $out .= '</body></html>';
  $out .= '
    <script src="https://code.jquery.com/jquery-1.12.4.js"></script>
    <script>
    (function ($) {
    $(document).ready(function(){

      // Show/hide Seat / Cell / Dining via a body class (reversible, print-safe).
      $(document).on("change", ".sc-toggle", function(){
          $("body").toggleClass("hide-" + $(this).data("t"), !this.checked);
      });

      $(document).on("click", ".replace-text", function(){
          $(".eng-place").html($("#eng-place-txt").val());
          $(".hin-place").html($("#hin-place-txt").val());
      });

    });
    })(jQuery);
    </script>
    ';
  print $out;
  exit;
}


function course_archive_lists($centre, $course)
{
	$prefix = "$centre-$course";
	dh_zero_day_list($centre, $course, $course, $prefix."-zero.pdf" );
	dh_generate_teacher_list($centre, $course);
	dh_generate_manager_list($centre, $course);
	dh_cell_list($centre, $course);
	dh_generate_seating_plan($centre, $course);
}

/* Sometimes new students can have course data, when old becomes new etc, a bit crazy  */
function zeroize_new_course_data($centre, $course)
{
	//$q = "update dh_applicant_course left join dh_applicant on ac_applicant=a_id set ac_10d=0, ac_stp=0, ac_spl=0, ac_20d=0, ac_30d=0, ac_tsc=0, ac_45d=0, ac_teacher=0 where a_center=$centre and a_course=$course and a_old=0 and ac_10d IS NOT NULL";
	$q = "delete dh_applicant_course from dh_applicant_course left join dh_applicant on ac_applicant=a_id where a_center=$centre and a_course=$course and a_old=0 and ac_10d IS NOT NULL";
	db_query($q);
}


