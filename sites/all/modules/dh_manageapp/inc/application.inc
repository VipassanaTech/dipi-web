<?php

/**
 * A name as it is saved: first letter of each word capital, the rest small ('NGUYỄN VĂN' ->
 * 'Nguyễn Văn'). Works for every alphabet; the old ucwords(strtolower()) knew only A-Z and left
 * accented capitals as they were ('NguyỄn'). A letter after a hyphen is a capital too ('Anne-Marie').
 */
function dh_name_case($name)
{
	return mb_convert_case((string) $name, MB_CASE_TITLE, 'UTF-8');
}

/**
 * A mobile as staff see it, with its country code: '+91 98765 43210' (each country in its own
 * style, e.g. '+977 984-1234567'). A number that is not valid, or holds text or two numbers, is
 * shown as stored after '+code'. No country code: the number as stored. Plain text; escape it
 * where it goes into HTML.
 */
function dh_format_mobile($cc, $num)
{
	$num = trim((string) $num);
	if ($num === '')
		return '';
	$c = ltrim(preg_replace('/\D/', '', (string) $cc), '0');
	$own_code = preg_match('/^\W*\+/', $num) || preg_match('/^00[1-9]/', preg_replace('/\D/', '', $num));
	if (!preg_match('/[\p{L}\/,;]/u', $num) && ($own_code || $c !== ''))
	{
		$util = \libphonenumber\PhoneNumberUtil::getInstance();
		try
		{
			$n = preg_replace('/\D/', '', $num);
			if ($own_code)
				$p = $util->parse('+'.preg_replace('/^00/', '', $n), NULL);
			else
			{
				$region = $util->getRegionCodeForCountryCode((int) $c);
				$p = ($region !== 'ZZ') ? $util->parse($n, $region) : NULL;
			}
			if ($p && $util->isValidNumber($p))
				return $util->format($p, \libphonenumber\PhoneNumberFormat::INTERNATIONAL);
		}
		catch (\libphonenumber\NumberParseException $e)
		{
		}
	}
	if ($own_code || $c === '')
		return $num;
	return '+'.$c.' '.$num;
}

/**
 * "Course Left" on the application form (owner, 25 Nov 2026): staff choose the COURSE DAY and the time from dropdowns
 * (no calendar) and DIPI works out the date. Day 0 = the course start date, Day N = start + N days: a 10-day course
 * from the 1st to the 12th has the 2nd as Day 1, the 11th as Day 10 and the 12th as Day 11. Saved as before in
 * aa_left_on ('Y-m-d H:i:00'), so the application view and reports are unchanged. Tested by tests/test-left-on.php.
 *
 * The course days a student can have left on, as array(day => "Day 3 · Thu 4 Dec") ("Course day · …" for a one-day
 * course), up to the course end and never after $today.
 */
function dh_left_day_options($start, $end, $today = NULL)
{
	$today = $today ? $today : date('Y-m-d');
	$s = $start ? strtotime($start) : FALSE;
	$e = $end ? strtotime($end) : FALSE;
	if ($s === FALSE || $e === FALSE || $e < $s)
		return array();
	$days = (int) round(($e - $s) / 86400);
	$out = array();
	for ($d = 0; $d <= $days; $d++)
	{
		$date = date('Y-m-d', strtotime(date('Y-m-d', $s)." +$d days"));
		if ($date > $today)
			break;
		$out[$d] = ($days == 0 ? 'Course day' : "Day $d").' · '.date('D j M', strtotime($date));
	}
	return $out;
}

// Hours for "Left on", 12-hour labels (value 0..23).
function dh_left_hour_options()
{
	$h = array();
	for ($i = 0; $i < 24; $i++)
		$h[$i] = ($i % 12 == 0 ? 12 : $i % 12).($i < 12 ? ' AM' : ' PM');
	return $h;
}

// Minutes for "Left on" in 15-minute steps; a saved odd minute ($keep) stays a choice so editing never changes it.
function dh_left_minute_options($keep = NULL)
{
	$m = array(0 => '00', 15 => '15', 30 => '30', 45 => '45');
	if ($keep !== NULL && $keep !== '' && is_numeric($keep) && !isset($m[(int) $keep]))
	{
		$m[(int) $keep] = sprintf('%02d', $keep);
		ksort($m);
	}
	return $m;
}

/** "Left on" as 'Y-m-d H:i:00' from a course day ('saved' = the date of $saved) and a time; '' when any part is not usable. */
function dh_left_on_value($start, $day, $hour, $minute, $saved = '')
{
	foreach (array($hour, $minute) as $x)
		if (!is_scalar($x) || !ctype_digit((string) $x))
			return '';
	if ((int) $hour > 23 || (int) $minute > 59)
		return '';
	if ($day === 'saved')
	{
		if (!preg_match('/^\d{4}-\d{2}-\d{2}/', (string) $saved) || substr($saved, 0, 4) == '0000')
			return '';
		$date = substr($saved, 0, 10);
	}
	elseif (is_scalar($day) && ctype_digit((string) $day) && $start && strtotime($start) !== FALSE)
		$date = date('Y-m-d', strtotime(date('Y-m-d', strtotime($start)).' +'.(int) $day.' days'));
	else
		return '';
	return sprintf('%s %02d:%02d:00', $date, $hour, $minute);
}

/** A saved "Left on" back into the form: day / hour / minute; day 'saved' (with its label) when outside the course dates. */
function dh_left_on_parts($start, $end, $left_on)
{
	$empty = array('day' => '', 'hour' => '', 'minute' => '', 'saved' => '');
	$t = ($left_on && substr($left_on, 0, 4) != '0000') ? strtotime($left_on) : FALSE;
	if (!$t)
		return $empty;
	$date = date('Y-m-d', $t);
	$out = array('day' => '', 'hour' => (int) date('G', $t), 'minute' => (int) date('i', $t), 'saved' => '');
	if ($start && $end && $date >= substr($start, 0, 10) && $date <= substr($end, 0, 10))
		$out['day'] = (int) round((strtotime($date) - strtotime(substr($start, 0, 10))) / 86400);
	else
	{
		$out['day'] = 'saved';
		$out['saved'] = 'Saved: '.date('D j M Y', $t).' (outside course dates)';
	}
	return $out;
}

/** "Left on" from the posted form for saving (the course start; 'saved' keeps the saved date); '' when not usable. */
function dh_left_on_from_input($input, $course_id, $app_id)
{
	$g = function ($k) use ($input) { return (isset($input[$k]) && is_scalar($input[$k])) ? (string) $input[$k] : ''; };
	$start = db_query("select c_start from dh_course where c_id = :c", array(':c' => $course_id))->fetchField();
	$saved = $app_id ? (string) db_query("select aa_left_on from dh_applicant_attended where aa_applicant = :a order by aa_id limit 1", array(':a' => $app_id))->fetchField() : '';
	return dh_left_on_value($start, $g('left_day'), $g('left_hour'), $g('left_minute'), $saved);
}

/** Course Left = Yes needs the day, the time and a comment (a clear message instead of the old save crash). */
function dh_left_validate(&$form_state)
{
	$in = isset($form_state['input']) && is_array($form_state['input']) ? $form_state['input'] : array();
	if (!isset($in['aa_left']) || (string) $in['aa_left'] !== '1')
		return;
	$g = function ($k) use ($in) { return (isset($in[$k]) && is_scalar($in[$k])) ? trim((string) $in[$k]) : ''; };
	if ($g('left_day') === '')
		form_set_error('left_day', t('Please choose the course day the student left.'));
	if ($g('left_hour') === '' || $g('left_minute') === '')
		form_set_error('left_hour', t('Please choose the time the student left (hour and minutes).'));
	if ($g('aa_left_comment') === '')
		form_set_error('aa_left_comment', t('Please write the Left comment.'));
}

function dh_ma_applicant_form($form, &$form_state, $edit_data = array())
{
	/*$conf_detail = '';
	if (trim($edit_data['a_conf_no']) <> '')
		$conf_detail = '<h2>Conf No: '.$edit_data['a_conf_no'].'</h2>';
	$form['a'] = array('#markup' => $conf_detail);
	*/
	$add = 0;
	if (count($edit_data) == 0)
		$add = 1;
	if ( isset($edit_data['ref']) && ($edit_data['ref'] == 1))
  {
		$add = 1;
    $ref_id = $edit_data['ref_id'];
    // drupal_set_message($ref_id);
  }
	if ($add)
	{
		$centre_id = arg(2);
		$course_id = arg(3);

	}
	else
	{
		$centre_id = $edit_data['a_center'];
		$course_id = $edit_data['a_course'];

	}
	if ($course_id == '')
	{
		// The Male/Female reload (system/ajax): the page address has no course here, so it comes from the form. Use it
		// only when it is a plain number of a course this user may open (course_id_load, as for the page address); the
		// centre is that course's own centre. Tested by tests/test-app-form-course.php.
		$posted = (isset($form_state['input']['course']) && is_scalar($form_state['input']['course'])) ? (string) $form_state['input']['course'] : '';
		$course_id = (ctype_digit($posted) && course_id_load($posted)) ? (int) $posted : 0;
		if (!$course_id)
		{
			$again = '<div class="messages error">' . t('Please open the form again.') . '</div>';
			return array('Attending' => array(
				'aa_section' => array('#markup' => '<div id="dropdown-section-replace">' . $again . '</div>'),
				'aa_acco' => array('#markup' => '<div id="dropdown-acco-replace"></div>'),
			));
		}
		$centre_id = (int) db_query("select c_center from dh_course where c_id = :c", array(':c' => $course_id))->fetchField();
	}
	$f_r = db_query("select c_name, c_finalized, c_start, c_end from dh_course where c_id = :c", array(':c' => $course_id))->fetchAssoc();
	$finalized = $f_r['c_finalized'];
	$course_name = l($f_r['c_name'], "course/$centre_id/$course_id");
	if ( $finalized )
	{
		drupal_set_message("Course has been Finalized, cannot add/edit application", "error");
		drupal_goto("course/$centre_id/$course_id");
	}

	$LC = $TEEN = $CHILD = false;

	$course_type_check = db_query("select td_val3, td_key from dh_course left join dh_type_detail on c_course_type=td_id where c_id = :c", array(':c' => $course_id))->fetchAssoc();

  $course_check = strtolower($course_type_check['td_val3']);
	if ($course_check == 'lc')
		$LC = true;
	elseif ($course_check == 'teen')
		$TEEN = true;
	elseif ($course_check == 'child')
		$CHILD = true;
		
	
	$group = 'Personal Information';
	$form['#attributes'] = array('class' => array('container-inline')); 
	$form[$group] = array('#type' => 'fieldset', '#title' => 'Personal Information',  '#collapsible' => true, '#collapsed' => false, '#prefix' => '<h2>'.$course_name.'</h2>');
	$form[$group]['a_f_name'] = array('#title' => 'First Name', '#type' => 'textfield', '#size' => '30', '#weight' => 1, 
		'#default_value' => isset($edit_data['a_f_name'])?$edit_data['a_f_name']:'', '#required' => 1, '#maxlength' => 50  );
	$form[$group]['a_m_name'] = array('#title' => 'Middle Name', '#type' => 'textfield', '#size' => '30', '#weight' => 2,
		'#default_value' => isset($edit_data['a_m_name'])?$edit_data['a_m_name']:'', '#maxlength' => 50);
	$form[$group]['a_l_name'] = array('#title' => 'Last Name', '#type' => 'textfield', '#size' => '30', '#weight' => 3, 
		'#default_value' => isset($edit_data['a_l_name'])?$edit_data['a_l_name']:'', '#required' => 1, '#maxlength' => 50);
	$form[$group]['a_gender'] = array('#title' => 'Gender', '#type' => 'radios', '#options' => array("M" => 'Male', 'F' => 'Female')  , 
		'#default_value' => isset($edit_data['a_gender'])?$edit_data['a_gender']:'M', '#weight' => 4, '#required' => 1 , 
		'#ajax' => array(
		      // most notably 'mousedown', 'blur', and 'submit'.
		      // 'event' => 'change',
		      'callback' => 'ajax_section_dropdown_callback',
		      'wrapper' => 'dropdown-section-replace',
		    ),
		);

	$form[$group]['a_dob'] = array('#title' => 'Date of Birth', '#type' => 'date_popup', '#size' => '20', '#weight' => 10, 
		'#default_value' => isset($edit_data['a_dob'])?$edit_data['a_dob']:'', '#date_format' => 'Y-m-d', '#datepicker_options' => array(
    		'maxDate' => 0, '#required' => 1, 
    		'dateFormat' => date_popup_format_to_popup('Y-m-d'),
    	),'#date_year_range' => '-100:-7', '#date_label_position' => 'above',
		'#theme_wrappers' => array('date_popup'), '#suffix' => ''); /*'<div class="form-item">DOB Checked<input type="checkbox" id="edit-checked-dob" /></div>'); */
	$form[$group]['age'] = array('#title' => 'Age', '#type' => 'textfield', '#size' => '5', '#weight' => 11, 
		'#default_value' => '', '#required' => 0, '#maxlength' => 10 );
	
	$country_codes = db_query("select c_isd_code, CONCAT(c_name,' ','(',c_isd_code,')') from dh_country order by c_name")->fetchAllKeyed();
	$country_codes['0'] = 'Choose';
	$form[$group]['a_mob_country'] = array('#title' => 'Country Code', '#type' => 'select', '#options' =>  $country_codes,  '#weight' => 12, 
		'#default_value' => isset($edit_data['a_mob_country'])?$edit_data['a_mob_country']:'0', '#required' => 0, );
	
	$form[$group]['a_phone_mobile'] = array('#title' => 'Mobile', '#type' => 'textfield', '#size' => '20', '#weight' => 13, 
		'#default_value' => isset($edit_data['a_phone_mobile'])?$edit_data['a_phone_mobile']:'', '#required' => 0, '#maxlength' => 18 );
	$form[$group]['a_phone_home'] = array('#title' => 'Phone (Home)', '#type' => 'textfield', '#size' => '20', '#weight' => 13.5, 
		'#default_value' => isset($edit_data['a_phone_home'])?$edit_data['a_phone_home']:'', '#required' => 0, '#maxlength' => 20 );	
	$form[$group]['a_phone_office'] = array('#title' => 'Phone (Office)', '#type' => 'textfield', '#size' => '20', '#weight' => 14, 
		'#default_value' => isset($edit_data['a_phone_office'])?$edit_data['a_phone_office']:'', '#required' => 0, '#maxlength' => 20 );


	$form[$group]['a_address'] = array('#title' => 'Address', '#type' => 'textarea',  
		'#default_value' => isset($edit_data['a_address'])?$edit_data['a_address']:'', '#rows' => 3,  '#weight' => 20, '#required' => 1, 
		'#suffix' => '', '#maxlength' => 255 ); 
	$form[$group]['a_old'] = array('#title' => 'Is Old Student', '#type' => 'radios', '#options' => array("0" => 'New', '1' => 'Old')  , 
		'#default_value' => isset($edit_data['a_old'])?$edit_data['a_old']:'0', '#weight' => 21, '#required' => 1);
	$form[$group]['a_type'] = array('#title' => 'Applicant Type', '#type' => 'radios', '#options' => array("Student" => 'Student', 'Sevak' => 'Sevak')  , 
		'#default_value' => isset($edit_data['a_type'])?$edit_data['a_type']:'Student', '#weight' => 22, '#required' => 1);
	$form[$group]['a_alist'] = array('#title' => 'A-List?', '#type' => 'checkbox',  '#weight' => 23, 
		'#default_value' => isset($edit_data['a_alist'])?$edit_data['a_alist']:'' );
	$form[$group]['a_monk'] = array('#title' => 'Non-householder?', '#type' => 'checkbox',  '#weight' => 24, 
		'#default_value' => isset($edit_data['a_monk'])?$edit_data['a_monk']:'' );


	$form[$group]['a_zip'] = array('#title' => 'Zip', '#type' => 'textfield', '#size' => '20', '#weight' => 25, 
		'#default_value' => (isset($edit_data['a_zip']))?$edit_data['a_zip']:'', '#maxlength' => 20 );
	$form[$group]['a_country'] = array('#title' => 'Country', '#type' => 'textfield', '#size' => '20', '#weight' => 26, 
		'#default_value' => isset($edit_data['a_country'])?$edit_data['a_country']:'', '#required' => 1, '#maxlength' => 5,
				'#attached' => array(
      		'library' => array(
        		array('system', 'ui.autocomplete'),
      	)),

	);
	$city_name = '';
	if (!$add)
	{
		if ($edit_data['a_city'] <> '')
			$city_name = db_query("select c_name from dh_city where c_id='".$edit_data['a_city']."'")->fetchField();
	}
	$form[$group]['a_state'] = array('#title' => 'State', '#type' => 'textfield', '#size' => '20', '#weight' => 27, 
		'#default_value' => isset($edit_data['a_state'])?$edit_data['a_state']:'', '#required' => 1, '#maxlength' => 5 );
	$form[$group]['a_city'] = array('#title' => 'City', '#type' => 'textfield', '#size' => '20', '#weight' => 28, 
		'#default_value' => $add?'':$city_name, '#description' => isset($edit_data['a_city_str'])?$edit_data['a_city_str']:'', '#maxlength' => 100);
	$modes = dh_application_mode_options(isset($edit_data['a_source'])?$edit_data['a_source']:'');
	$form[$group]['a_source'] = array('#title' => 'Application Mode', '#type' => 'select', '#options' => $modes, '#weight' => 29,
		'#default_value' => isset($edit_data['a_source'])?$edit_data['a_source']:'', '#required' => 1  );


	$form[$group]['a_education'] = array('#title' => 'Education', '#type' => 'textfield', '#size' => '20', '#weight' => 35, 
		'#default_value' => isset($edit_data['a_education'])?$edit_data['a_education']:'', '#required' => 0, '#maxlength' => 100 );
	$form[$group]['a_occupation'] = array('#title' => 'Occupation', '#type' => 'textfield', '#size' => '20', '#weight' => 36, 
		'#default_value' => isset($edit_data['a_occupation'])?$edit_data['a_occupation']:'', '#required' => 0, '#maxlength' => 100 );
	if ( !($TEEN || $CHILD))
	{
		$form[$group]['a_company'] = array('#title' => 'Company', '#type' => 'textfield', '#size' => '20', '#weight' => 37, 
		'#default_value' => isset($edit_data['a_company'])?$edit_data['a_company']:'', '#required' => 0, '#maxlength' => 150 );
	}
	
	$form[$group]['a_department'] = array('#title' => 'Dept', '#type' => 'textfield', '#size' => '20', '#weight' => 38, 
		'#default_value' => isset($edit_data['a_department'])?$edit_data['a_department']:'', '#required' => 0, '#maxlength' => 100 );
	$form[$group]['a_designation'] = array('#title' => 'Designation', '#type' => 'textfield', '#size' => '20', '#weight' => 39, 
		'#default_value' => isset($edit_data['a_designation'])?$edit_data['a_designation']:'', '#required' => 0, '#maxlength' => 100);


	// Every photo ID the applicant has: one box each, all saved (the submit handler
	// copies every a_* field). The PDF prints only one of them, as the note above
	// the boxes says (order kept in step with map_application_fields in pdf.inc).
	$form[$group]['dh_photo_id_note'] = array('#type' => 'markup', '#weight' => 40.9,
		'#markup' => '<div class="dh-photo-id-note">The application PDF shows only one ID: the first one filled, '
			.'in this order: Aadhaar, Passport, National ID, PAN.</div>');
	$id_weight = 41;
	foreach (dh_photo_id_fields() as $k => $label)
	{
		$form[$group][$k] = array('#title' => $label, '#type' => 'textfield', '#size' => '20', '#weight' => $id_weight,
			'#default_value' => isset($edit_data[$k]) ? $edit_data[$k] : '', '#required' => 0, '#maxlength' => 20 );
		$id_weight += 0.01;
	}
  $form[$group]['ae_id_issued_by'] = array('#title' => 'ID Issued By', '#type' => 'textfield', '#size' => '20', '#weight' => 42.1,
    '#default_value' => isset($edit_data['ae_id_issued_by'])?$edit_data['ae_id_issued_by']:'', '#required' => 0, '#maxlength' => 100 );
    $form[$group]['ae_id_issued'] = array('#title' => 'ID Issued Date', '#type' => 'date_popup', '#size' => '20', '#weight' => 42.3,
    '#default_value' => isset($edit_data['ae_id_issued'])?$edit_data['ae_id_issued']:'', '#date_format' => 'Y-m-d', '#datepicker_options' => array(
        'maxDate' => 0, '#required' => 0,
        'dateFormat' => date_popup_format_to_popup('Y-m-d'),
      ), '#date_label_position' => 'above',
    '#theme_wrappers' => array('date_popup'), '#suffix' => '',
    '#wrapper_attributes' => array('class' => array('dh-id-issued-date')));   // sits beside "ID Issued By" (see manageapp.css)
	// Nationality is picked from dh_country.c_nationality, the same list the
	// application forms now offer, so entries match instead of adding more
	// free-text spellings (Indian / India / IN / Indain were all in use).
	$nationalities = db_query("select c_nationality, c_nationality from dh_country where c_nationality <> '' order by c_nationality")->fetchAllKeyed();
	$current_nationality = isset($edit_data['ae_nationality']) ? trim($edit_data['ae_nationality']) : '';
	// Applications entered before the list existed hold values that are not in
	// it. Keep the stored value selectable, otherwise opening an old application
	// would either reject it as an illegal choice or quietly blank the field.
	if ( ($current_nationality <> '') && !isset($nationalities[$current_nationality]) )
		$nationalities[$current_nationality] = $current_nationality.' (existing value)';
	$form[$group]['ae_nationality'] = array('#title' => 'Nationality', '#type' => 'select', '#weight' => 19.5,
		'#options' => array('' => 'Choose') + $nationalities, '#chosen' => TRUE,
		'#default_value' => $current_nationality, '#required' => 0 );
	$form[$group]['a_langs'] = array('#title' => 'Languages Known', '#type' => 'textfield', '#size' => '25', '#weight' => 43, 
		'#default_value' => isset($edit_data['a_langs'])?$edit_data['a_langs']:'', '#required' => 0, '#maxlength' => 50 );
	$form[$group]['a_email'] = array('#title' => 'Email', '#type' => 'textfield', '#size' => '25', '#weight' => 44, 
		'#default_value' => isset($edit_data['a_email'])?$edit_data['a_email']:'', '#required' => 1, '#maxlength' => 100 );

	$proficiency = db_query("select td_key, td_key from dh_type_detail where td_type='LANG-PROFICIENCY'")->fetchAllKeyed();
	$proficiency[''] = 'Choose';
	$langs = db_query("select l_name, l_name from dh_languages order by l_name")->fetchAllKeyed();
	$langs[''] = 'Choose';
	$form[$group]['a_lang_1'] = array('#title' => 'Course Language 1', '#type' => 'select', '#options' =>  $langs,  '#weight' => 45, 
		'#default_value' => isset($edit_data['a_lang_1'])?$edit_data['a_lang_1']:'', '#required' => 0, );
	$form[$group]['a_lang_1_level'] = array('#title' => 'Lang 1 Proficiency', '#type' => 'select', '#options' =>  $proficiency,  '#weight' => 46, 
		'#default_value' => isset($edit_data['a_lang_1_level'])?$edit_data['a_lang_1_level']:'', '#required' => 0, );

	$form[$group]['a_lang_2'] = array('#title' => 'Course Language 2', '#type' => 'select', '#options' =>  $langs,  '#weight' => 47, 
		'#default_value' => isset($edit_data['a_lang_2'])?$edit_data['a_lang_2']:'', '#required' => 0, );
	$form[$group]['a_lang_2_level'] = array('#title' => 'Lang 2 Proficiency', '#type' => 'select', '#options' =>  $proficiency,  '#weight' => 48, 
		'#default_value' => isset($edit_data['a_lang_2_level'])?$edit_data['a_lang_2_level']:'', '#required' => 0, );

	$form[$group]['a_lang_3'] = array('#title' => 'Course Language 3', '#type' => 'select', '#options' =>  $langs,  '#weight' => 49, 
		'#default_value' => isset($edit_data['a_lang_3'])?$edit_data['a_lang_3']:'', '#required' => 0, );
	$form[$group]['a_lang_3_level'] = array('#title' => 'Lang 3 Proficiency', '#type' => 'select', '#options' =>  $proficiency,  '#weight' => 50, 
		'#default_value' => isset($edit_data['a_lang_3_level'])?$edit_data['a_lang_3_level']:'', '#required' => 0, );

	$form[$group]['a_lang_discourse'] = array('#title' => 'Discourse/Instructions Language', '#type' => 'select', '#options' =>  $langs,  '#weight' => 51, 
		'#default_value' => isset($edit_data['a_lang_discourse'])?$edit_data['a_lang_discourse']:'', '#required' => 0, );
	$form[$group]['a_lang_discourse_level'] = array('#title' => 'Disc Lang Proficiency', '#type' => 'select', '#options' =>  $proficiency,  '#weight' => 52, 
		'#default_value' => isset($edit_data['a_lang_discourse_level'])?$edit_data['a_lang_discourse_level']:'', '#required' => 0, );


  $group = 'Photo';
  $form[$group] = array('#type' => 'fieldset', '#title' => 'Photo',  '#collapsible' => true, '#collapsed' => false);
  // Photo editor: preview + auto face-crop (35x45) + mobile camera. Best-effort;
  // if a library fails the plain file input still works. See js/app-photo.js.
  $_dh_mp = drupal_get_path('module', 'dh_manageapp');
  drupal_add_css($_dh_mp.'/libraries/cropperjs/cropper.min.css');
  drupal_add_css($_dh_mp.'/css/app-photo.css');
  drupal_add_js($_dh_mp.'/libraries/cropperjs/cropper.min.js');
  drupal_add_js($_dh_mp.'/js/app-photo.js');
  drupal_add_js(array('dhAppPhoto' => array('picoPath' => base_path().$_dh_mp.'/libraries/picojs/')), 'setting');
	$photo = '';
	if (isset($edit_data['a_photo']))
	{
		$photo = '<div class="right"><img width="220px" src="'.file_create_url($edit_data['a_photo']).'"/></div>';
		if ($edit_data['a_uri'] <> '')
		{
			//$photo = '<div class="right"><a href="'.file_create_url($edit_data['a_uri']).'"><img width="220px" src="'.file_create_url($edit_data['a_photo']).'"/></a></div>';
			$photo = '<div class="right"><a target="_blank" href="'.file_create_url("show-application/".arg(1)).'"><img width="220px" src="'.file_create_url("show-photo/".arg(1)).'"/></a></div>';
		}
		if ($add)
		{
			$form['a_photo'] = array('#type' => 'hidden', '#value' => $edit_data['a_photo']);	
      if ($ref_id)
      {
        $photo = '<div class="right"><img width="220px" src="'.file_create_url("show-photo/".$ref_id).'"/></div>';
      }
		}
	}

  $form[$group]['upload_photo'] = array('#title' => 'add/change photo', '#type' => 'file',
    '#default_value' => '' , '#required' => 0, '#suffix' => $photo,);

	/* Its own block, ahead of Additional Information. Fieldsets here carry no
	   '#weight', so they render in the order they are added to $form - defining
	   this group before the next one is what puts it above. */
	$group = 'Emergency Contact';
	$form[$group] = array('#type' => 'fieldset', '#title' => 'Emergency Contact',  '#collapsible' => true, '#collapsed' => false);
	$form[$group]['a_emergency_name'] = array('#title' => 'Emergency Name', '#type' => 'textfield',
		'#default_value' => isset($edit_data['a_emergency_name'])?$edit_data['a_emergency_name']:'', '#size' => 30,  '#weight' => 1,
		'#required' => 0, '#maxlength' => 100);
	$form[$group]['a_emergency_relation'] = array('#title' => 'Emergency Relation', '#type' => 'textfield',
		'#default_value' => isset($edit_data['a_emergency_relation'])?$edit_data['a_emergency_relation']:'', '#size' => 30,  '#weight' => 2,
		'#required' => 0, '#maxlength' => 100);
	$form[$group]['a_emergency_num'] = array('#title' => 'Emergency Contact No', '#type' => 'textfield',
		'#default_value' => isset($edit_data['a_emergency_num'])?$edit_data['a_emergency_num']:'', '#size' => 20,  '#weight' => 3,
		'#required' => 0, '#maxlength' => 50);

	$group = 'Additional Information';
	$form[$group] = array('#type' => 'fieldset', '#title' => 'Additional Information',  '#collapsible' => true, '#collapsed' => false);
	$form[$group]['ae_desc_physical'] = array('#title' => 'Physical Health', '#type' => 'textarea',  
		'#default_value' => isset($edit_data['ae_desc_physical'])?$edit_data['ae_desc_physical']:'', '#rows' => 3,  '#weight' => 50, '#required' => 0,
		);
	$form[$group]['ae_desc_mental'] = array('#title' => 'Mental Health', '#type' => 'textarea',  
		'#default_value' => isset($edit_data['ae_desc_mental'])?$edit_data['ae_desc_mental']:'', '#rows' => 3,  '#weight' => 51, 
		'#required' => 0);

  $form[$group]['ae_desc_addiction_past'] = array('#title' => 'Past Addiction Details', '#type' => 'textarea',
    '#default_value' => isset($edit_data['ae_desc_addiction_past'])?$edit_data['ae_desc_addiction_past']:'', '#rows' => 3,  '#weight' => 52,
    '#required' => 0);

	$form[$group]['ae_desc_addiction_current'] = array('#title' => 'Current Addiction Details', '#type' => 'textarea',
		'#default_value' => isset($edit_data['ae_desc_addiction_current'])?$edit_data['ae_desc_addiction_current']:'', '#rows' => 3,  '#weight' => 52.1,
		'#required' => 0);
	/* These two used to be concatenated into this single textarea, which meant the
	   "previously practised" text was written back into the current-technique
	   column on every save - 5,479 records on production already end with their
	   own _old value, and 1,263 contain it two or more times. They are edited
	   separately now so each column keeps only its own text. */
	$form[$group]['ae_desc_other_technique'] = array('#title' => 'Other Meditation Techniques (current)', '#type' => 'textarea',
		'#default_value' => isset($edit_data['ae_desc_other_technique'])?$edit_data['ae_desc_other_technique']:'',
		'#rows' => 3,  '#weight' => 53, '#required' => 0);

	$form[$group]['ae_desc_other_technique_old'] = array('#title' => 'Other Meditation Techniques (previously practised)', '#type' => 'textarea',
		'#default_value' => isset($edit_data['ae_desc_other_technique_old'])?$edit_data['ae_desc_other_technique_old']:'',
		'#rows' => 3,  '#weight' => 53.1, '#required' => 0);

	$form[$group]['ae_teach_other_details'] = array('#title' => 'Teaches / assists with another technique - details', '#type' => 'textarea',
		'#default_value' => isset($edit_data['ae_teach_other_details'])?$edit_data['ae_teach_other_details']:'',
		'#rows' => 3,  '#weight' => 53.2, '#required' => 0,
		'#description' => 'Printed with the two boxes above in the "Reiki / spiritual healing / other meditation" answer.');

	$form[$group]['ae_desc_medication'] = array('#title' => 'Medication', '#type' => 'textarea',  
		'#default_value' => isset($edit_data['ae_desc_medication'])?$edit_data['ae_desc_medication']:'', '#rows' => 3,  '#weight' => 54, 
		'#required' => 0);
	$form[$group]['ae_pregnant_detail'] = array('#title' => 'Pregnancy Details', '#type' => 'textarea',
		'#default_value' => $add?'':$edit_data['ae_pregnant_detail'], '#rows' => 3,  '#weight' => 55, '#required' => 0, '#maxlength' => 100);

	$form[$group]['ae_desc_special_requirement'] = array('#title' => 'Special Needs', '#type' => 'textarea',
		'#default_value' => isset($edit_data['ae_desc_special_requirement'])?$edit_data['ae_desc_special_requirement']:'',
		'#rows' => 3,  '#weight' => 55.1, '#required' => 0,
		'#description' => 'Anything the applicant wishes to add, e.g. special needs. Printed as the last question on the form.');

	/* Emergency contact now lives in its own block, defined before this group. */
	$form[$group]['a_internal_note'] = array('#title' => 'Internal Note', '#type' => 'textarea',  
		'#default_value' => isset($edit_data['a_internal_note'])?$edit_data['a_internal_note']:'', '#rows' => 3,  '#weight' => 59, '#required' => 0, '#maxlength' => 200);
	/* Was "Recommended By", which read as though it meant a referring teacher.
	   The column is a_learn_about_vip and it prints as question 1 on the form:
	   "How did you learn about Vipassana, or who introduced you to this course?" */
	$form[$group]['a_learn_about_vip'] = array('#title' => 'How Learned About Vipassana', '#type' => 'textarea',
		'#default_value' => isset($edit_data['a_learn_about_vip'])?$edit_data['a_learn_about_vip']:'', '#rows' => 3,  '#weight' => 60, '#required' => 0, '#maxlength' => 500,
		'#description' => 'How the applicant heard about Vipassana, or who introduced them to this course.');

	$form[$group]['a_purpose'] = array('#title' => 'Reason for Attending', '#type' => 'textarea',
		'#default_value' => isset($edit_data['a_purpose'])?$edit_data['a_purpose']:'',
		'#rows' => 3,  '#weight' => 61, '#required' => 0,
		'#description' => 'Why the applicant wants to take this course.');
	$form[$group]['a_friend_family_details'] = array('#title' => 'Friend/Family Details', '#type' => 'textarea',  
 		'#default_value' => isset($edit_data['a_friend_family_details'])?$edit_data['a_friend_family_details']:'', '#rows' => 3,  '#weight' => 61, '#required' => 0, '#maxlength' => 255);
	$form[$group]['a_extra'] = array('#title' => 'Other Information', '#type' => 'textarea',  
 		'#default_value' => isset($edit_data['a_extra'])?$edit_data['a_extra']:'', '#rows' => 3,  '#weight' => 62, '#required' => 0);



	$group = 'Course Information';
	$form[$group] = array('#type' => 'fieldset', '#title' => 'Course Information',  '#collapsible' => true, '#collapsed' => false);
	$form[$group]['ac_teen'] = array('#title' => 'Teenagers', '#type' => 'textfield', '#size' => '5', '#weight' => 59, 
		'#default_value' => isset($edit_data['ac_teen'])?$edit_data['ac_teen']:'0', '#required' => 0, '#maxlength' => 5 );
	$form[$group]['ac_10d'] = array('#title' => '10 Day', '#type' => 'textfield', '#size' => '5', '#weight' => 60, 
		'#default_value' => isset($edit_data['ac_10d'])?$edit_data['ac_10d']:'0', '#required' => 0, '#maxlength' => 5 );
	$form[$group]['ac_stp'] = array('#title' => 'STP', '#type' => 'textfield', '#size' => '5', '#weight' => 61, 
		'#default_value' => isset($edit_data['ac_stp'])?$edit_data['ac_stp']:'0', '#required' => 0, '#maxlength' => 5 );
	$form[$group]['ac_spl'] = array('#title' => 'Special', '#type' => 'textfield', '#size' => '5', '#weight' => 62, 
		'#default_value' => isset($edit_data['ac_spl'])?$edit_data['ac_spl']:'0', '#required' => 0, '#maxlength' => 5 );
	$form[$group]['ac_20d'] = array('#title' => '20 Day', '#type' => 'textfield', '#size' => '5', '#weight' => 63, 
		'#default_value' => isset($edit_data['ac_20d'])?$edit_data['ac_20d']:'0', '#required' => 0, '#maxlength' => 5 );
	$form[$group]['ac_30d'] = array('#title' => '30 Day', '#type' => 'textfield', '#size' => '5', '#weight' => 64, 
		'#default_value' => isset($edit_data['ac_30d'])?$edit_data['ac_30d']:'0', '#required' => 0, '#maxlength' => 5 );
	$form[$group]['ac_45d'] = array('#title' => '45 Day', '#type' => 'textfield', '#size' => '5', '#weight' => 65, 
		'#default_value' => isset($edit_data['ac_45d'])?$edit_data['ac_45d']:'0', '#required' => 0, '#maxlength' => 5 );
	$form[$group]['ac_60d'] = array('#title' => '60 Day', '#type' => 'textfield', '#size' => '5', '#weight' => 66, 
		'#default_value' => isset($edit_data['ac_60d'])?$edit_data['ac_60d']:'0', '#required' => 0, '#maxlength' => 5 );
	$form[$group]['ac_tsc'] = array('#title' => 'TSC', '#type' => 'textfield', '#size' => '5', '#weight' => 67, 
		'#default_value' => isset($edit_data['ac_tsc'])?$edit_data['ac_tsc']:'0', '#required' => 0, '#maxlength' => 5 );
	$form[$group]['ac_service'] = array('#title' => 'Seva', '#type' => 'textfield', '#size' => '5', '#weight' => 68, 
		'#default_value' => isset($edit_data['ac_service'])?$edit_data['ac_service']:'0', '#required' => 0, '#maxlength' => 5 );
	$form[$group]['ac_teacher'] = array('#title' => '&nbsp;&nbsp;Is a Teacher?', '#type' => 'radios', 
		'#options' => array('0' => 'No', '1' => 'Yes'), '#weight' => 69, 
		'#default_value' => isset($edit_data['ac_teacher'])?$edit_data['ac_teacher']:'0', '#required' => 0, );

	$form[$group]['ac_teacher_code'] = array( '#title' => 'Teacher AT Code',  '#type' => 'textfield', 
		'#weight' => 1, '#size' => 25, '#required' => 0, '#weight' => 70,
		'#default_value' => isset($edit_data['ac_teacher_code'])?$edit_data['ac_teacher_code']:'',
 		'#attached' => array(
      		'library' => array(
        		array('system', 'ui.autocomplete'),
      	)),
	 ) ;

	$year = array('' => 'Choose');
	for($i=1960; $i<=date('Y'); $i++ )	$year[$i] = $i;
	$month = array('' => 'Choose', '1' => 'Jan', '2' => 'Feb', '3' => 'Mar', '4' => 'Apr', '5' => 'May', '6' => 'Jun', '7' => 'Jul', 
		'8' => 'Aug', '9' => 'Sep', '10' => 'Oct', '11' => 'Nov', '12' => 'Dec');
	$day = array('' => 'Choose');
	for($i=1; $i<=31; $i++ ) $day[$i] = sprintf("%02d", $i);

	$form[$group]['ac_first_location_str'] = array('#title' => 'First Course Location', '#type' => 'textfield', '#size' => '25', '#weight' => 75, 
		'#default_value' => isset($edit_data['ac_first_location_str'])?$edit_data['ac_first_location_str']:'', 
		'#required' => 0, '#maxlength' => 100 );
	$form[$group]['ac_first_teacher_str'] = array('#title' => 'First Course Teacher', '#type' => 'textfield', '#size' => '25', '#weight' => 76, 
		'#default_value' => isset($edit_data['ac_first_teacher_str'])?$edit_data['ac_first_teacher_str']:'', '#required' => 0, '#maxlength' => 100 );
	$form[$group]['ac_first_year'] = array('#title' => 'Year', '#type' => 'select', '#multiple' => false, '#options' => $year , '#weight' => 77, 
		'#default_value' => isset($edit_data['ac_first_year'])?$edit_data['ac_first_year']:'', '#required' => 0, );
	$form[$group]['ac_first_month'] = array('#title' => 'Month', '#type' => 'select', '#options' => $month , '#multiple' => false, '#weight' => 78, 
		'#default_value' => isset($edit_data['ac_first_month'])?$edit_data['ac_first_month']:'', '#required' => 0, );
	$form[$group]['ac_first_day'] = array('#title' => 'Day', '#type' => 'select', '#options' => $day ,'#multiple' => false, '#weight' => 79, 
		'#default_value' => isset($edit_data['ac_first_day'])?$edit_data['ac_first_day']:'', '#required' => 0, );

	$form[$group]['ac_last_location_str'] = array('#title' => 'Last Course Location', '#type' => 'textfield', '#size' => '25', '#weight' => 80, 
		'#default_value' => isset($edit_data['ac_last_location_str'])?$edit_data['ac_last_location_str']:'', '#required' => 0, '#maxlength' => 100 );
	$form[$group]['ac_last_teacher_str'] = array('#title' => 'Last Course Teacher', '#type' => 'textfield', '#size' => '25', '#weight' => 81, 
		'#default_value' => isset($edit_data['ac_last_teacher_str'])?$edit_data['ac_last_teacher_str']:'', '#required' => 0, '#maxlength' => 100);
	$form[$group]['ac_last_year'] = array('#title' => 'Year', '#type' => 'select', '#multiple' => false, '#options' => $year , '#weight' => 82, 
		'#default_value' => isset($edit_data['ac_last_year'])?$edit_data['ac_last_year']:'', '#required' => 0, );
	$form[$group]['ac_last_month'] = array('#title' => 'Month', '#type' => 'select', '#options' => $month , '#multiple' => false, '#weight' => 83, 
		'#default_value' => isset($edit_data['ac_last_month'])?$edit_data['ac_last_month']:'', '#required' => 0, );
	$form[$group]['ac_last_day'] = array('#title' => 'Day', '#type' => 'select', '#options' => $day ,'#multiple' => false, '#weight' => 84, 
		'#default_value' => isset($edit_data['ac_last_day'])?$edit_data['ac_last_day']:'', '#required' => 0, );
	$form[$group]['ac_practice_details'] = array('#title' => 'Practice Details', '#type' => 'textarea',  
		'#default_value' => $add?'':$edit_data['ac_practice_details'], '#rows' => 3,  '#weight' => 85, '#required' => 0);
	$form[$group]['ae_seva_details'] = array('#title' => 'Seva Details', '#type' => 'textarea',  
		'#default_value' => $add?'':$edit_data['ae_seva_details'], '#rows' => 3,  '#weight' => 86, '#required' => 0, '#maxlength' => 300);

	if ( $LC )
	{
		$group = 'Long Course Information';
		$form[$group] = array('#type' => 'fieldset', '#title' => $group,  '#collapsible' => true, '#collapsed' => false);
		$course_types = db_query("select td_key, td_val1 from dh_type_detail where td_type='COURSE-TYPE' and td_val2 > 1")->fetchAllKeyed();
		$course_types[''] = 'Choose';
		$form[$group]['al_recent_sat_type'] = array('#title' => 'Recent Course Sat', '#type' => 'select', '#weight' => 1, '#options' => $course_types, 
			'#default_value' => isset($edit_data['al_recent_sat_type'])?$edit_data['al_recent_sat_type']:'', '#required' => 0, );
		$form[$group]['al_last_lc_type'] = array('#title' => 'Last LC Course', '#type' => 'select', '#weight' => 2, '#options' => $course_types, 
			'#default_value' => isset($edit_data['al_last_lc_type'])?$edit_data['al_last_lc_type']:'', '#required' => 0, );
		$form[$group]['al_last_lc_location'] = array('#title' => 'Last LC Course Location', '#type' => 'textfield', '#size' => '25', '#weight' => 3, 
			'#default_value' => isset($edit_data['al_last_lc_location'])?$edit_data['al_last_lc_location']:'', '#required' => 0, '#maxlength' => 30 );
		$form[$group]['al_last_lc_teacher'] = array('#title' => 'Last LC Course Teacher', '#type' => 'textfield', '#size' => '25', '#weight' => 4, 
			'#default_value' => isset($edit_data['al_last_lc_teacher'])?$edit_data['al_last_lc_teacher']:'', '#required' => 0, '#maxlength' => 100 );
		$form[$group]['al_last_lc_date'] = array('#title' => 'LC Date', '#type' => 'textfield', '#weight' => 5, '#size' => 20,
			'#default_value' => isset($edit_data['al_last_lc_date'])?$edit_data['al_last_lc_date']:'', '#required' => 0, '#maxlength' => 100,
			'#description' => 'e.g. 15/08/2019 or Aug 2019. A year alone cannot give the gap.' );

		$form[$group]['al_committed'] = array('#title' => 'Fully Committed?', '#type' => 'radios', 
			'#options' => array('0' => 'No', '1' => 'Yes'), '#weight' => 6, 
			'#default_value' => isset($edit_data['al_committed'])?$edit_data['al_committed']:'0', '#required' => 0, );
		$form[$group]['al_exclusive_2yrs'] = array('#title' => 'Exclusively Involved?', '#type' => 'radios', 
			'#options' => array('0' => 'No', '1' => 'Yes'), '#weight' => 7, 
			'#default_value' => isset($edit_data['al_exclusive_2yrs'])?$edit_data['al_exclusive_2yrs']:'0', '#required' => 0, );
		$form[$group]['al_5_precepts'] = array('#title' => 'Maintained 5 Precepts?', '#type' => 'radios', 
			'#options' => array('0' => 'No', '1' => 'Yes'), '#weight' => 8, 
			'#default_value' => isset($edit_data['al_5_precepts'])?$edit_data['al_5_precepts']:'0', '#required' => 0, );
		$form[$group]['al_intoxicants'] = array('#title' => 'Abstained Intoxicants?', '#type' => 'radios', 
			'#options' => array('0' => 'No', '1' => 'Yes'), '#weight' => 9, 
			'#default_value' => isset($edit_data['al_intoxicants'])?$edit_data['al_intoxicants']:'0', '#required' => 0, );
		$form[$group]['al_sexual_misconduct'] = array('#title' => 'Abstained Sexual Misconduct?', '#type' => 'radios', 
			'#options' => array('0' => 'No', '1' => 'Yes'), '#weight' => 10, 
			'#default_value' => isset($edit_data['al_sexual_misconduct'])?$edit_data['al_sexual_misconduct']:'0', '#required' => 0, );

        $form[$group]['al_committed_details'] = array('#title' => 'Fully Committed Details', '#type' => 'textarea',
            '#rows' => 3, '#weight' => 10.1,  '#maxlength' => 250,
            '#default_value' => isset($edit_data['al_committed_details'])?$edit_data['al_committed_details']:'', '#required' => 0, );

        $form[$group]['al_exclusive_2yrs_details'] = array('#title' => 'Exclusively Involved Details', '#type' => 'textarea',
            '#rows' => 3, '#weight' => 10.2,  '#maxlength' => 250,
            '#default_value' => isset($edit_data['al_exclusive_2yrs_details'])?$edit_data['al_exclusive_2yrs_details']:'', '#required' => 0, );

        $form[$group]['al_5_precepts_details'] = array('#title' => 'Maintained 5 Precepts Details', '#type' => 'textarea',
            '#rows' => 3, '#weight' => 10.3,  '#maxlength' => 250,
            '#default_value' => isset($edit_data['al_5_precepts_details'])?$edit_data['al_5_precepts_details']:'', '#required' => 0, );


		$form[$group]['al_at_year'] = array('#title' => 'If AT Year Apptd?', '#type' => 'textfield', 
			'#size' => 5, '#weight' => 11, '#maxlength' => 10,
			'#default_value' => isset($edit_data['al_at_year'])?$edit_data['al_at_year']:'', '#required' => 0, );
		$form[$group]['al_daily_practice_yrs'] = array('#title' => 'Daily Practice Yrs?', '#type' => 'textfield', 
			'#size' => 5, '#weight' => 12, '#maxlength' => 10,
			'#default_value' => isset($edit_data['al_daily_practice_yrs'])?$edit_data['al_daily_practice_yrs']:'', '#required' => 0, );
		$form[$group]['al_daily_practice_details'] = array('#title' => 'Daily Practice Details?', '#type' => 'textfield', 
			'#size' => 80, '#weight' => 13, '#maxlength' => 150, 
			'#default_value' => isset($edit_data['al_daily_practice_details'])?$edit_data['al_daily_practice_details']:'', '#required' => 0, );


		$form[$group]['al_relationship'] = array('#title' => 'In Relationship?', '#type' => 'radios', 
			'#options' => array('0' => 'No', '1' => 'Yes'), '#weight' => 14, 
			'#default_value' => isset($edit_data['al_relationship'])?$edit_data['al_relationship']:'0', '#required' => 0,
			'#suffix' => '<div class="relationship">' );
		$form[$group]['al_relationship_lifelong'] = array('#title' => 'LifeLong?', '#type' => 'radios', 
			'#options' => array('0' => 'No', '1' => 'Yes'), '#weight' => 15, 
			'#default_value' => isset($edit_data['al_relationship_lifelong'])?$edit_data['al_relationship_lifelong']:'0', '#required' => 0, 
			'#suffix' => '');
		$form[$group]['al_spouse_name'] = array('#title' => 'Spouse Name', '#type' => 'textfield', 
			'#size' => 40, '#weight' => 16, '#maxlength' => 60, 
			'#default_value' => isset($edit_data['al_spouse_name'])?$edit_data['al_spouse_name']:'', '#required' => 0,
			 );

		$form[$group]['al_relation_harmonious'] = array('#title' => 'Relation Harmonious?', '#type' => 'radios', 
			'#options' => array('0' => 'No', '1' => 'Yes'), '#weight' => 17, 
			'#default_value' => isset($edit_data['al_relation_harmonious'])?$edit_data['al_relation_harmonious']:'0', '#required' => 0, );
		$form[$group]['al_spouse_approve'] = array('#title' => 'Spouse In Favor?', '#type' => 'radios', 
			'#options' => array('0' => 'No', '1' => 'Yes'), '#weight' => 18, 
			'#default_value' => isset($edit_data['al_spouse_approve'])?$edit_data['al_spouse_approve']:'0', '#required' => 0, );
		$form[$group]['al_spouse_meditator'] = array('#title' => 'Is Spouse Meditator?', '#type' => 'radios', 
			'#options' => array('0' => 'No', '1' => 'Yes'), '#weight' => 19, 
			'#default_value' => isset($edit_data['al_spouse_meditator'])?$edit_data['al_spouse_meditator']:'0', '#required' => 0, );
		$form[$group]['al_spouse_other_technique'] = array('#title' => 'Spouse Other Technique?', '#type' => 'radios', 
			'#options' => array('0' => 'No', '1' => 'Yes'), '#weight' => 20, 
			'#default_value' => isset($edit_data['al_spouse_other_technique'])?$edit_data['al_spouse_other_technique']:'0', '#required' => 0,
			'#suffix' => '</div>' );


		$form[$group]['al_left_course_details'] = array('#title' => 'Refused Admission/Left Course Details', '#type' => 'textarea', 
			'#rows' => 3, '#weight' => 21,  '#maxlength' => 250,
			'#default_value' => isset($edit_data['al_left_course_details'])?$edit_data['al_left_course_details']:'', '#required' => 0, );
		$form[$group]['al_reduce_practice_details'] = array('#title' => 'Asked to reduce meditation Details', '#type' => 'textarea', 
			'#rows' => 3, '#weight' => 22, '#maxlength' => 250,
			'#default_value' => isset($edit_data['al_reduce_practice_details'])?$edit_data['al_reduce_practice_details']:'', '#required' => 0, );
		$form[$group]['al_personal_tragedy_details'] = array('#title' => 'Personal Tragedy in Last year Details', '#type' => 'textarea', 
			'#rows' => 3, '#weight' => 23, '#maxlength' => 250,
			'#default_value' => isset($edit_data['al_personal_tragedy_details'])?$edit_data['al_personal_tragedy_details']:'', '#required' => 0, );
		$form[$group]['al_difficulty_details'] = array('#title' => 'Any Difficulties encountered Details', '#type' => 'textarea', 
			'#rows' => 3, '#weight' => 24, '#maxlength' => 250,
			'#default_value' => isset($edit_data['al_difficulty_details'])?$edit_data['al_difficulty_details']:'', '#required' => 0, );
		$form[$group]['al_special_req_details'] = array('#title' => 'Special Requirement Details', '#type' => 'textarea', 
			'#rows' => 3, '#weight' => 25,
			'#default_value' => isset($edit_data['al_special_req_details'])?$edit_data['al_special_req_details']:'', '#required' => 0, );
		$form[$group]['al_additional_info'] = array('#title' => 'Any Additional Information', '#type' => 'textarea', 
			'#rows' => 3, '#weight' => 26,
			'#default_value' => isset($edit_data['al_additional_info'])?$edit_data['al_additional_info']:'', '#required' => 0, );
		$form[$group]['al_arrival'] = array('#title' => 'Arrival at Centre?', '#type' => 'textfield', 
			 '#weight' => 27, '#maxlength' => 100,
			'#default_value' => isset($edit_data['al_arrival'])?$edit_data['al_arrival']:'', '#required' => 0, );	

		$form[$group]['al_recommending'] = array('#title' => 'Recommending AT', '#type' => 'textfield', 
			 '#weight' => 29, '#maxlength' => 100,
			'#default_value' => isset($edit_data['al_recommending'])?$edit_data['al_recommending']:'', '#required' => 1,
      '#attributes' => array(
        'placeholder' => t('Start typing AT Name for suggestions, then select the AT.'),
      ),
				'#attached' => array(
      		'library' => array(
        		array('system', 'ui.autocomplete'),
      	)),

		);	

    $options_area_t = db_query("select CONCAT(t_f_name, ' ', t_l_name) as 'name', CONCAT(t_f_name, ' ', t_l_name, '  ', IF(t_area != '', CONCAT('(',t_area,')'), '')) as 'area' from dh_teacher where (t_cat=1 or t_full_t=1 or t_lc_area=1) and t_status='Active' order by t_f_name, t_l_name")->fetchAllKeyed();
    $options_area_t[''] = 'Select CAT/T';
    $al_area_at_title = 'Area Teacher / Full-T';

    if($course_type_check['td_key'] == '60-DayOSC')
    {
      $options_area_t = db_query("select CONCAT(t_f_name, ' ', t_l_name) as 'name', CONCAT(t_f_name, ' ', t_l_name, '  ', IF(t_area != '', CONCAT('(',t_area,')'), '')) as 'area' from dh_teacher where t_cat=1 and t_status='Active' order by t_f_name, t_l_name")->fetchAllKeyed();
      $options_area_t[''] = 'Select CAT';
      $al_area_at_title = 'Area Teacher';
    }

    if($edit_data['al_area_at'])
    {
      $options_area_t[$edit_data['al_area_at']] = $edit_data['al_area_at'];
    }



		$form[$group]['al_area_at'] = array('#title' => $al_area_at_title, '#type' => 'select',
			 '#weight' => 30, '#maxlength' => 100, '#options' => $options_area_t,
			'#default_value' => isset($edit_data['al_area_at'])?$edit_data['al_area_at']:'', '#required' => 0,
		);	

    if ($add)
    {
      $form[$group]['al_recommending']['#default_value'] = '';
      $form[$group]['al_area_at']['#default_value'] = '';
    }

	}

	if ( $TEEN || $CHILD)
	{
		$group = 'Teenagers/Children Course Information';
		$form[$group] = array('#type' => 'fieldset', '#title' => $group,  '#collapsible' => true, '#collapsed' => false);
		$form[$group]['ae_father'] = array('#title' => 'Name of Father', '#type' => 'textfield', '#weight' => 0,
			'#default_value' => isset($edit_data['ae_father'])?$edit_data['ae_father']:'', '#required' => 0, );
		$form[$group]['ae_mother'] = array('#title' => 'Name of Mother', '#type' => 'textfield', '#weight' => 1,
			'#default_value' => isset($edit_data['ae_mother'])?$edit_data['ae_mother']:'', '#required' => 0, );
		$form[$group]['ae_parent_course'] = array('#title' => 'Parents have attended course?', '#type' => 'radios', 
			'#options' => array('0' => 'No', '1' => 'Yes'), '#weight' => 2,
			'#default_value' => isset($edit_data['ae_parent_course'])?$edit_data['ae_parent_course']:'0', '#required' => 0, );
		$form[$group]['ae_teen_std'] = array('#title' => 'Studying in Class', '#type' => 'textfield', '#weight' => 3,
			'#default_value' => isset($edit_data['ae_teen_std'])?$edit_data['ae_teen_std']:'', '#required' => 0, );
		$form[$group]['a_company'] = array('#title' => 'School/College', '#type' => 'textfield', '#size' => '20', '#weight' => 4,
		'#default_value' => isset($edit_data['a_company'])?$edit_data['a_company']:'', '#required' => 0, '#maxlength' => 150 );
		$form[$group]['ae_ch_course_detail'] = array('#title' => 'Children Course Details', '#type' => 'textarea',  
		'#default_value' => $add?'':$edit_data['ae_ch_course_detail'], '#rows' => 3,  '#weight' => 5, '#required' => 0, '#maxlength' => 300);
		$form[$group]['ae_ch_practice_detail'] = array('#title' => 'Anapana Practice Details', '#type' => 'textarea',  
		'#default_value' => $add?'':$edit_data['ae_ch_practice_detail'], '#rows' => 3,  '#weight' => 6, '#required' => 0, '#maxlength' => 100);
		/* $form[$group]['al_recommending'] = array('#title' => 'Recommending AT', '#type' => 'textfield', 
			 '#weight' => 3, '#maxlength' => 100,
			'#default_value' => isset($edit_data['al_recommending'])?$edit_data['al_recommending']:'', '#required' => 1, );*/
	}

	$group = 'Attending';
	//$sections = array('' => 'Choose', 'A' => 'A', 'B' => 'B');
	//$rooms = array('' => 'Choose', '110' => '110', '201' => '201');
	$cells = array('' => 'Choose');
	//$sections = array('' => 'Choose');
	$groups = array();
	$halls_course = isset($edit_data['a_course']) ? (int) $edit_data['a_course'] : 0;
	for($i=1; $i<10; $i++)
		$groups[$i] = $i . ($halls_course ? dh_halls_tail($halls_course, $i, 'code') : '');   // "2 · DH3" at 2+ hall centres; the value stays 2

	$attended = 0;	
	if (!$add)
	{
		// if (isset($edit_data['aa_acco']) && ($edit_data['aa_acco'] <> '') )
    if ($edit_data['a_attended'] == 1)
			$attended = 1;		
	}
	$gender_selected = isset($form_state['values']['a_gender']) ? $form_state['values']['a_gender'] : 'M';

	$room_info = '';
	if (!$add)
		if (isset($edit_data['aa_acco']) && ($edit_data['aa_acco'] <> '') )
			$room_info = '<h2>'.$edit_data['aa_section'].'-'.$edit_data['aa_acco'].' (<a id="change-room" href="#">Change Room</a>)</h2>';
	$form[$group] = array('#type' => 'fieldset', '#title' => 'Attending Course',  '#collapsible' => true, '#collapsed' => false);
	$form[$group]['attending'] = array('#title' => '&nbsp;Attending Course?', '#type' => 'radios', 
		'#options' => array('0' => 'No', '1' => 'Yes') ,'#weight' => 48, 
		'#default_value' => $attended, '#required' => 0, '#suffix' => '<div id="room-info"><p>'.$room_info.'</p></div><div id="attending-fields"><div id="room-section">'
		  );

	$temp = _ajax_get_section_options($gender_selected, $centre_id);
	$form[$group]['aa_section'] = array('#title' => 'Section', '#type' => 'select', '#options' => _ajax_get_section_options($gender_selected, $centre_id) ,'#multiple' => false, '#weight' => 49, 
		'#default_value' => $add?key( array_splice($temp, 1)):$edit_data['aa_section'], '#required' => 0, 
		'#ajax' => array(
		      // most notably 'mousedown', 'blur', and 'submit'.
		      // 'event' => 'change',
		      'callback' => 'ajax_acco_dropdown_callback',
		      'wrapper' => 'dropdown-acco-replace',
		    ),
		'#prefix' => '<div id="dropdown-section-replace">', '#suffix' => '</div>'
	 );
	$section_selected = isset($form_state['values']['aa_section']) ? $form_state['values']['aa_section'] : '';

	$form['acco_old'] = array('#type' => 'hidden', '#value' => $add?'':$edit_data['aa_acco']);
	$form['course'] = array('#type' => 'hidden', '#value' => $course_id);
	$form['centre'] = array('#type' => 'hidden', '#value' => $centre_id);
	$form[$group]['aa_acco'] = array('#title' => 'Room', '#type' => 'select', 
		'#options' => _ajax_get_acco_options($section_selected, $gender_selected, $centre_id, $course_id) ,'#multiple' => false, '#weight' => 50,
		//'#default_value' => $add?'':$edit_data['aa_acco'], '#required' => 0,
		'#default_value' => '', '#required' => 0,
		'#prefix' => '<div id="dropdown-acco-replace">' , '#suffix' => '</div>');
	$form[$group]['aa_laundry'] = array('#title' => 'Laundry Token', '#type' => 'textfield', '#size' => 5, '#weight' => 90, 
		'#default_value' => $add?'':$edit_data['aa_laundry'], '#required' => 0, '#prefix' => '</div>' );
	$form[$group]['aa_valuable'] = array('#title' => 'Valuable Token', '#type' => 'textfield', '#size' => 5, '#weight' => 91, 
		'#default_value' => $add?'':$edit_data['aa_valuable'], '#required' => 0, );
	$form[$group]['aa_cell'] = array('#title' => 'Cell No', '#type' => 'textfield', '#size' => 5 , '#weight' => 92, 
		'#default_value' => $add?'':$edit_data['aa_cell'], '#required' => 0, );
	$form[$group]['aa_cell_fixed'] = array('#title' => '&nbsp;Cell No Fixed?', '#type' => 'checkbox',  '#weight' => 93, 
		'#default_value' => $add?'0':$edit_data['aa_cell_fixed'], '#required' => 0, );


	$form[$group]['aa_comment'] = array('#title' => 'Comments', '#type' => 'textarea', '#maxlength' => 200,  
		'#default_value' => $add?'':$edit_data['aa_comment'], '#rows' => 3,  '#weight' => 95, '#required' => 0);

	$special = '';
	if (!$add)
	{
		if ($edit_data['aa_chowky']) $special = 'chowky';	
		if ($edit_data['aa_chair']) $special = 'chair';
		if ($edit_data['aa_backrest']) $special = 'backrest';		
	}

	$form[$group]['special'] = array('#title' => 'Special Seating', '#type' => 'radios', 
		'#options' => array('' => 'None', "chowky" => 'Chowky', 'chair' => 'Chair', 'backrest' => 'BackRest')  , 
		'#default_value' => $special, '#weight' => 96, '#required' => 0);

	$form[$group]['aa_group'] = array('#title' => 'Group', '#type' => 'select', 
		'#options' => $groups  , 
		'#default_value' => $add?'1':$edit_data['aa_group'] , '#weight' => 97, '#required' => 0 , '#suffix' => '</div>');

	$group = "Course Left";
	$form[$group] = array('#type' => 'fieldset', '#title' => 'Course Left',  '#collapsible' => true, '#collapsed' => false);
	$form[$group]['aa_left'] = array('#title' => 'Course Left', '#type' => 'radios', 
		'#options' => array('0' => 'No', "1" => 'Yes')  , 
		'#default_value' => isset($edit_data['aa_left'])?$edit_data['aa_left']:'0', '#weight' => 98, '#required' => 0,
    '#suffix' => '<div id="left-fields">');
	// Left on = course day + time from dropdowns (dh_left_day_options); DIPI works out the date when saving.
	$left = dh_left_on_parts($f_r['c_start'], $f_r['c_end'], ($add || !isset($edit_data['aa_left_on'])) ? '' : $edit_data['aa_left_on']);
	$day_options = dh_left_day_options($f_r['c_start'], $f_r['c_end']);
	if ($left['day'] === 'saved')
		$day_options['saved'] = $left['saved'];
	elseif ($left['day'] !== '' && !isset($day_options[$left['day']]))
	{
		$all_days = dh_left_day_options($f_r['c_start'], $f_r['c_end'], '9999-12-31');
		if (isset($all_days[$left['day']]))
			$day_options[$left['day']] = $all_days[$left['day']];
	}
	$left_required = array('required' => array(':input[name="aa_left"]' => array('value' => '1')));
	$form[$group]['left_day'] = array('#title' => 'Left on (course day)', '#type' => 'select', '#weight' => 99,
		'#options' => array('' => 'Choose day') + $day_options, '#default_value' => $left['day'], '#states' => $left_required,
		'#description' => 'Day 0 is the course start date.');
	$form[$group]['left_hour'] = array('#title' => 'Time', '#type' => 'select', '#weight' => 99.1,
		'#options' => array('' => 'Hour') + dh_left_hour_options(), '#default_value' => $left['hour'], '#states' => $left_required);
	$form[$group]['left_minute'] = array('#title' => 'Minutes', '#type' => 'select', '#weight' => 99.2,
		'#options' => array('' => 'Min') + dh_left_minute_options($left['minute']), '#default_value' => $left['minute'], '#states' => $left_required);
	$form[$group]['aa_left_comment'] = array('#title' => 'Left Comments', '#type' => 'textarea', '#states' => $left_required,
		'#default_value' => $add?'':$edit_data['aa_left_comment'], '#rows' => 3,  '#weight' => 100, '#required' => 0,'#maxlength' => 150, '#suffix' => '</div>');


	if ($add)
		$action = 'Add Application';
	else
		$action = 'Update';
	//$form['return'] = array('#type' => 'hidden', '#value' => $_SERVER['REQUEST_URI']);
	$form['sub'] = array('#type' => 'submit', '#value' => $action, '#weight' => 110);

	// $js ='
	// 	(function ($) {
	// 		function check_teacher()
	// 		{
	// 			if($("input[name=ac_teacher_code]:checked").val() == "1")
	// 				$("#edit-ac-teacher-code").prop("disabled", false);
	// 			else
	// 			{
	// 				$("#edit-ac-teacher-code").prop("disabled", true);
	// 				$("#edit-ac-teacher-code").val("");
	// 			}
	// 		}
	// 		function check_oldstudent()
	// 		{
	// 			if($("input[name=a_old]:checked").val() == "1")
	// 				$("#edit-course-information :input").prop("disabled", false);
	// 			else
	// 				$("#edit-course-information :input").prop("disabled", true);

	// 		}
	// 		function check_attending()
	// 		{
	// 			if($("input[name=attending]:checked").val() == "1")
    //             {
	// 				$("#attending-fields :input").prop("disabled", false);
    //                 $("#edit-aa-left :input").prop("disabled", false);
    //             }
	// 			else
    //             {
	// 				$("#attending-fields :input").prop("disabled", true);
    //                 $("#edit-aa-left :input").prop("disabled", true);
    //             }
	// 		}
	// 		$(document).ready(function(){
	// 			check_attending();
	// 			check_teacher();
	// 			$("input[type=radio][name=attending]").change(function(){
	// 				check_attending();
	// 			});
	// 			$("input[type=radio][name=a_old]").change(function(){
	// 				check_oldstudent();
	// 			});
	// 			$("input[type=radio][name=ac_teacher_code]").change(function(){
	// 				alert("called");
	// 				check_teacher();
	// 			});

	// 			$("#edit-ac-teacher-code").autocomplete({
	// 				source: function( request, response ) {
	// 					$("#edit-ac-teacher-code").addClass( "throbbing" );
	// 			        $.ajax({
	// 			          url: "/autocomplete/get-teacher/" + request.term,
	// 			          dataType: "json",
	// 			          success: function( data ) {
	// 			          	$("#edit-ac-teacher-code").removeClass( "throbbing" );
	// 			            response( data );
	// 			          }
	// 			        });
	// 				},
	// 	  			minLength: 1,
	// 	  			select: function( event, ui ) {
	// 	        		//console.log( "Selected: " + ui.item.value + " aka " + ui.item.code );
	// 	        		$( "#edit-ac-teacher-code" ).val( ui.item.code );
	// 	        		return false;
	// 	      		}
	// 	  		});

	// 		});
	// 	})(jQuery);
	// ';
	// drupal_add_css(drupal_get_path( 'module', 'dh_manageapp').'/css/manageapp.css');
	// //drupal_add_js($js, 'inline');
	// drupal_add_js(drupal_get_path('module', 'dh_manageapp').'/js/location-common.js');
	// drupal_add_js(drupal_get_path('module', 'dh_manageapp').'/js/manageapp.js');


  $form['#attached']['css'][] = drupal_get_path( 'module', 'dh_manageapp').'/css/manageapp.css';
  $form['#attached']['js'][] = drupal_get_path('module', 'dh_manageapp').'/js/location-common.js';
  $form['#attached']['js'][] = drupal_get_path('module', 'dh_manageapp').'/js/manageapp.js';
  drupal_add_css(drupal_get_path('module', 'dh_manageapp').'/css/select2.min.css');
  drupal_add_js(drupal_get_path('module', 'dh_manageapp').'/js/select2.min.js');

	return $form;
}

function ajax_section_dropdown_callback($form, $form_state) {
	$form['Attending']['aa_section']['#value'] = '';
  	return $form['Attending']['aa_section'];
}

function ajax_acco_dropdown_callback($form, $form_state) {

//	if ($form_state['input']['aa_acco'] <> '')
//		$form['Attending']['aa_acco']['#options'][$form_state['input']['aa_acco']] = $form_state['input']['aa_acco']; 
	$form['Attending']['aa_acco']['#value'] = '';
  	return $form['Attending']['aa_acco'];
}

function _ajax_get_section_options($gender, $centre)
{
	$sections = array('' => 'Choose');
	if (dh_rooms_centre_has_rooms($centre))
	{
		$acco = dh_rooms_acco($centre);
		$g = strtoupper($gender);
		$labels = dh_rooms_section_labels($centre);
		if (isset($acco[$g]))
			foreach (array_keys($acco[$g]) as $sec)
				$sections[$sec] = isset($labels[$g][$sec]) ? $labels[$g][$sec] : $sec;   // "CODE — Full name"; the value stays the code
		return $sections;
	}
	$res = db_query("select csa_section from dh_center_setting_acco where csa_center = :c and csa_gender = :g and csa_deleted = 0", array(':c' => $centre, ':g' => $gender));
	while($r = $res->fetchAssoc())
		$sections[$r['csa_section']] = $r['csa_section'];
	return $sections;
}

function _ajax_get_acco_options($section, $gender, $centre, $course)
{
	$rooms = array('' => 'Choose');

	if (dh_rooms_centre_has_rooms($centre))
	{
		$acco = dh_rooms_acco($centre);
		$g = strtoupper($gender);
		if (isset($acco[$g][$section]))
			foreach ($acco[$g][$section] as $p)
				$rooms[$p] = $p;
	}
	else
	{
		$result = db_query("select csa_room from dh_center_setting_acco where csa_center = :c and csa_section = :s and csa_gender = :g and csa_deleted = 0", array(':c' => $centre, ':s' => $section, ':g' => $gender));
		while($r = $result->fetchAssoc())
		{
			$temp = explode(",", $r['csa_room'] );
			foreach ($temp as $v)
			{
				$v = trim($v);
				if ($v === '')
					continue;
				$temp1 = explode(":", $v);
				if (count($temp1) == 2)
				{
					for($i = (int) trim($temp1[0]); $i <= (int) trim($temp1[1]); $i++)
						$rooms[ $i ] = $i;
				}
				else
					$rooms[$v] = $v;
			}
		}
	}
	// Places already given in this course (compared trimmed: old saves can start with a space). In a shared
	// (male + female) section a place is taken by anyone, so the side is not compared there.
	$shared = dh_rooms_is_shared(dh_rooms_shared_sections($centre), $section) ? 1 : 0;
	$result = db_query("select trim(aa_acco) as acco from dh_applicant_attended left join dh_applicant on aa_applicant = a_id where a_course = :course and (:shared = 1 or a_gender = :g) and trim(aa_section) = :s and trim(aa_acco) <> ''", array(':course' => $course, ':shared' => $shared, ':g' => $gender, ':s' => trim($section)));
	while($r = $result->fetchAssoc())
		if ( isset($rooms[$r['acco']]) )
			unset($rooms[$r['acco']]);
	return $rooms;
}

// The photo-ID columns on dh_applicant with their labels, in the order the edit
// form shows them. (The PDF picks one by its own order - see map_application_fields.)
function dh_photo_id_fields()
{
	return array('a_aadhar' => 'Aadhaar', 'a_pancard' => 'PAN', 'a_passport' => 'Passport', 'a_voter_id' => 'National ID');
}

// Is this a real ID number, one that can tell a person apart? Not a placeholder
// typed when there is no ID ("NO", "-", "NIL", "ADHAR CARD", "0000",
// "999999999999") and not a masked number ("XXXX XXXX 1234", "BCSPH****H").
// Referral matching uses only real IDs, so one person's placeholder never
// "matches" another person's placeholder.
function dh_id_usable($value)
{
	$value = (string) $value;
	$n = strtoupper(preg_replace('/[^0-9A-Za-z]/', '', $value));
	if (strpos($value, '*') !== false || strpos($n, 'XXXX') !== false)
		return false;      // masked
	return strlen($n) >= 6 && preg_match('/[0-9]/', $n) && !preg_match('/^(.)\1+$/', $n);
}

// The person details used by referral matching, taken from a row whose columns
// carry $prefix: 'a_' for an application (dh_applicant), 's_' for a referral's
// person (dh_student).
function dh_referral_who($row, $prefix)
{
	$who = array();
	foreach (array('f_name', 'l_name', 'email', 'phone_mobile', 'pancard', 'aadhar', 'voter_id', 'passport') as $k)
		$who[$k] = isset($row[$prefix.$k]) ? trim((string) $row[$prefix.$k]) : '';
	return $who;
}

// THE referral matching rule, in one place for both directions (set_referral and
// update_referral_flag): an applicant and a referral's person are the same when
//   - ANY real ID (PAN, Aadhaar, National ID, Passport) is equal on both sides, or
//   - first + last name are equal together with the email or the mobile.
// Placeholders ("NO", "-") and masked IDs never match (dh_id_usable).
// $who = the known side (dh_referral_who), $col = column prefix of the side being
// searched: 's.s_' for referrals' people, 'a.a_' for applications.
// Returns array(condition, args, id_first, id_first_args) - id_first is an ORDER BY
// expression ranking a match by what matched, in the order set_referral always used:
// PAN, Aadhaar, National ID, Passport, then name - with its own args (pass them only
// when the ORDER BY is used) - or NULL if there is nothing to match on.
// $p = placeholder prefix, so that two calls can share one query (default 'rm').
function dh_referral_match_sql($who, $col, $p = 'rm')
{
	$or = $args = $id_order = $order_args = array();
	foreach (array('pancard', 'aadhar', 'voter_id', 'passport') as $rank => $k)
		if (dh_id_usable($who[$k]))
		{
			$or[] = "{$col}{$k} = :{$p}_$k";
			$args[":{$p}_$k"] = $who[$k];
			$id_order[] = "when {$col}{$k} = :{$p}o_$k then $rank";      // own placeholder: never reuse one
			$order_args[":{$p}o_$k"] = $who[$k];
		}
	// Name + contact rule. Its args are added only when the clause itself is: an
	// unused placeholder value makes PDO reject the whole query (HY093).
	$contact = $contact_args = array();
	if ($who['email'] !== '')
	{
		$contact[] = "{$col}email = :{$p}_email";
		$contact_args[":{$p}_email"] = $who['email'];
	}
	if ($who['phone_mobile'] !== '')
	{
		$contact[] = "{$col}phone_mobile = :{$p}_mobile";
		$contact_args[":{$p}_mobile"] = $who['phone_mobile'];
	}
	if ($contact && $who['f_name'] !== '' && $who['l_name'] !== '')
	{
		$or[] = "({$col}f_name = :{$p}_f and {$col}l_name = :{$p}_l and (".implode(' or ', $contact)."))";
		$args += $contact_args;
		$args[":{$p}_f"] = $who['f_name'];
		$args[":{$p}_l"] = $who['l_name'];
	}
	if (!$or)
		return NULL;
	// '' when there is no real ID: a bare number in ORDER BY would mean a column position.
	$id_first = $id_order ? '(case '.implode(' ', $id_order).' else 9 end)' : '';
	return array('('.implode(' or ', $or).')', $args, $id_first, $order_args);
}

// The value a field of this form was loaded with (trimmed; '' if none), found in
// whichever fieldset holds it rather than by naming the fieldset.
function dh_form_default_value($form, $key)
{
	foreach (element_children($form) as $grp)
		if (isset($form[$grp][$key]['#default_value']))
			return trim($form[$grp][$key]['#default_value']);
	return '';
}

function dh_ma_applicant_form_validate($form, &$form_state)
{
	if ($form_state['input']['a_gender'] == '')
        form_set_error('a_gender', t('Gender not selected'));

	// A new application is saved only in a course of the centre in the page address (inc/transfer-add.inc).
	if (arg(1) == 'add' && !dh_xfer_course_in_centre(arg(3), arg(2)))
		form_set_error('', t('This course belongs to another centre. Please open the form again from the course.'));

	dh_left_validate($form_state);   // Course Left = Yes: day, time and comment

    $teacher_code = $form_state['input']['ac_teacher_code'];
    if (!preg_match("/-/",$teacher_code) && (strpos($teacher_code, " ") !== false)) {
        form_set_error('ac_teacher_code', t('Incorrect AT code.	Please choose AT name from the drop down list'));
    }

  // drupal_set_message("<pre>".print_r($form_state['input'], true)."</pre>");
  // drupal_set_message("upload_photo:  {$form_state['input']['upload_photo']}");

  $validators = array(
    'file_validate_extensions' => array('png jpg jpeg'),
    'file_validate_size' => array(10*1024*1024),
  );

  $file = file_save_upload('upload_photo', $validators);

  if (isset($file))
  {
    $form_state['storage']['file'] = $file;
    // drupal_set_message("<pre>".print_r($file, true)."</pre>");
  }
  elseif(isset($form_state['storage']['file']))
  {
    unset($form_state['storage']['file']);
  }

  if (!valid_email_address($form_state['input']['a_email']))
    form_set_error('a_email', t('Please enter a valid email address.'));

  /* This form is where most unreadable last-LC dates come from - around eighty a
     year, against none from dhamma.org since 2022. The gap since the last long
     course is worked out from it and shown to the AT, and a value like "2016" or
     "Dec" cannot produce one.

     Only check it when the operator has actually changed the field. Roughly 4,900
     existing rows hold something unreadable, and refusing those outright would
     stop the application being saved at all - a worse problem than the one being
     fixed here. The check accepts every format parse_last_lc_date() does, so a
     record that arrived from dhamma.org, the schedule site or the app is never
     rejected for a format DIPI itself is happy to store. */
  $lc_date = isset($form_state['input']['al_last_lc_date']) ? trim($form_state['input']['al_last_lc_date']) : '';
  /* Find the stored value wherever the field sits rather than naming its fieldset:
     if that name ever changed, a hardcoded lookup would quietly return nothing,
     every existing value would look edited, and legacy records would stop saving. */
  $lc_date_was = '';
  foreach (element_children($form) as $grp)
    if (isset($form[$grp]['al_last_lc_date']['#default_value']))
      $lc_date_was = trim($form[$grp]['al_last_lc_date']['#default_value']);
  /* Photo ID numbers: letters, digits, space, - and / only, so the IDs stay clean
     for the student match at course finalize (check_student()). As with the LC date,
     only an ID the operator changed is checked, so an existing odd value never
     blocks saving the rest of the form. */
  foreach (dh_photo_id_fields() as $k => $label)
  {
    $id_now = isset($form_state['input'][$k]) ? trim($form_state['input'][$k]) : '';
    if ( ($id_now <> '') && ($id_now <> dh_form_default_value($form, $k)) && !preg_match('#^[A-Za-z0-9 /-]+$#', $id_now) )
      form_set_error($k, t('@label: use only letters, numbers, spaces, - and /.', array('@label' => $label)));
  }

  if ( ($lc_date <> '') && ($lc_date <> $lc_date_was) && (parse_last_lc_date($lc_date) === false) )
    form_set_error('al_last_lc_date', t('Last LC Date is not a date DIPI can read, so the gap since the last long course cannot be worked out. Use a full date or a month and year, for example 15/08/2019, 2019-08-15, Aug 2019 or 08/2019. A year on its own is not enough.'));

  /* Attending Course? = Yes marks the application attended and Confirmed (dh_ma_applicant_form_submit). A long-course
     application needs both reviews approved first - the Zero Day popup checks the same (dh_lc_attend_block). */
  if (!empty($form_state['input']['attending']))
  {
    $lc_block = '';
    if (arg(2) == 'edit')
      $lc_block = dh_lc_attend_block((int) arg(1));
    elseif (arg(1) == 'add')
      $lc_block = dh_lc_attend_block(0, (int) arg(3));
    if ($lc_block !== '')
      form_set_error('attending', $lc_block);
  }
}

function dh_ma_applicant_form_submit($form, &$form_state)
{
	global $user;
	$input = $form_state['input'];
	$ajax = '';
	if (arg(2) == 'edit')
		$ajax = arg(3);
	elseif ( arg(1) == 'add')
		$ajax = arg(4); 

	foreach ($form_state['input'] as $key => $value) 
	{
		if ( substr($key,0,2) == 'a_')
			$app[$key] = $value;
		if ( substr($key,0,3) == 'ac_')
		{
			$app_ac[$key] = $value;
		}
		if ( substr($key,0,3) == 'ae_')
			$app_ae[$key] = trim($value);
		if ( substr($key,0,3) == 'aa_')
			$app_aa[$key] = $value;
		if ( substr($key,0,3) == 'al_')
			$app_al[$key] = $value;
	}
	$app['a_medication'] = $app['a_problem_physical'] = $app['a_problem_mental'] = $app['a_addiction_current'] = $app['a_other_technique'] = 0;
	if ( trim($input['ae_desc_medication']) <> '' )
		$app['a_medication'] = 1;
	if ( trim($input['ae_desc_physical']) <> '' )
		$app['a_problem_physical'] = 1;
	if ( trim($input['ae_desc_mental']) <> '' )
		$app['a_problem_mental'] = 1;
  if ( trim($input['ae_desc_addiction_past']) <> '' )
    $app['a_addiction_past'] = 1;
	if ( trim($input['ae_desc_addiction_current']) <> '' )
		$app['a_addiction_current'] = 1;
	if ( trim($input['ae_desc_other_technique']) <> '' )
		$app['a_other_technique'] = 1;
	/* Derived from their detail boxes, the same way as every flag above, so the
	   flag can never disagree with the text the operator actually entered. */
	$app['a_other_technique_old'] = 0;
	if ( isset($input['ae_desc_other_technique_old']) && trim($input['ae_desc_other_technique_old']) <> '' )
		$app['a_other_technique_old'] = 1;
	$app['a_special_req'] = 0;
	if ( isset($input['ae_desc_special_requirement']) && trim($input['ae_desc_special_requirement']) <> '' )
		$app['a_special_req'] = 1;

    if ( trim($input['a_friend_family_details']) <> '' )
        $app['a_friend_family'] = 1;

	// Photo ID numbers (already copied in with the other a_* fields): a changed box
	// is saved trimmed, and an emptied one removes that ID. An untouched box is left
	// out, so the stored value (often NULL) is not rewritten.
	foreach (array_keys(dh_photo_id_fields()) as $k)
		if (isset($app[$k]))
		{
			if (trim($app[$k]) === dh_form_default_value($form, $k))
				unset($app[$k]);
			else
				$app[$k] = trim($app[$k]);
		}

	if (isset($input['a_alist']) && ($input['a_alist']))
		$app['a_alist'] = 1;
	else
		$app['a_alist'] = 0;

	if (isset($input['a_monk']) && ($input['a_monk']))
		$app['a_monk'] = 1;
	else
		$app['a_monk'] = 0;

  if(!($app_ae['ae_id_issued']['date']))
  {
    unset($app_ae['ae_id_issued']);
  }


	if ($app['a_city'] <> '')
	{	
		// Text boxes: always given to the query as values (an apostrophe in the city made the save fail).
		$city_id = db_query("select c_id from dh_city where c_country = :country and c_state = :state and c_name = :name limit 1",
			array(':country' => $app['a_country'], ':state' => $app['a_state'], ':name' => $app['a_city']))->fetchField();
		if ( $city_id <> '')
			$app['a_city'] = $city_id;
		else
		{
				$q = "select ci.c_id from dh_pin_code p left join dh_city ci on p.pc_city=ci.c_id left join 
					dh_state s on (ci.c_state=s.s_code and ci.c_country=s.s_country) left join dh_country co on ci.c_country=co.c_code where 
					pc_pin = :pin limit 0,1";
				$city = db_query($q, array(':pin' => $app['a_zip']))->fetchField();
				if ($city > 0)
					$app['a_city'] = $city;
				else
				{
					/* We just could not find the city, so lets just add it */
					$f['c_country'] = $app['a_country'];
					$f['c_state'] = $app['a_state'];
					$f['c_name'] = $app['a_city'];
					$city = db_insert('dh_city')->fields($f)->execute();
					$app['a_city'] = $city;
				}
			//unset($app['a_city']);

		}

	}
	else
		unset($app['a_city']);
	if (!isset($app_aa['aa_left']))
		$app_aa['aa_left'] = 0;
	elseif ($app_aa['aa_left'])
	{
		$app['a_status'] = 'Left';
	}

	if ($input['attending'] && ( !$app_aa['aa_left']) ) 
		$app['a_attended'] = 1;
	else
		$app['a_attended'] = 0;
	$app['a_updated_by'] = $user->uid;
	$app['a_updated'] = date('Y-m-d H:i:s');
	$a = 'N';
	if ($app['a_old']) $a = 'O';
	if ( strtolower($app['a_type']) == 'sevak' )
		$new = 'S'.$app['a_gender'];
	else
		$new = $a.$app['a_gender'];

	$extra_id = $app_course_id = $app_attended_id = $app_lc_id = $app_id = ''; 
	$course_id = 0; $centre_id = 0;

	//if (trim($app['a_dob']) == '')
	//	unset($app['a_dob']);
	$status_ce = db_query("select td_key, td_val1 from dh_type_detail where td_type = 'COURSE-SYSTEM-STATUS' and td_key in ('STATUS-CONFIRMED', 'STATUS-EXPECTED') ")->fetchAllKeyed();
   $app['a_f_name'] = dh_name_case($app['a_f_name']);
   $app['a_l_name'] = dh_name_case($app['a_l_name']);

	if (arg(2) == 'edit')
	{
		$app_id = arg(1);
		$res = db_query("select a_course, a_conf_no, a_center, a_status from dh_applicant where a_id=$app_id")->fetchAssoc();
		$course_id = $res['a_course'];
		$centre_id = $res['a_center'];
		$old_status = $res['a_status'];

		if ($input['attending'] || in_array($old_status, array_values($status_ce) )  )
		{
			if (!isset($app['a_status'])) $app['a_status'] = '';
			if ( $app['a_status'] <> 'Left' )
			{
				$app['a_status'] =  $status_ce['STATUS-CONFIRMED'];

        if($old_status == $status_ce['STATUS-EXPECTED'])
          $app['a_status'] =  $old_status;

				$conf_no = $res['a_conf_no'];
				if ( strlen($new) == 2 )
				{
					if (( $conf_no == '' ) || ( substr($conf_no,0,2) <> $new ))
					{
						$new_conf_no = $new.db_query("select nextval1('".$res['a_course']."-$new')")->fetchField();
						$app['a_conf_no'] = $new_conf_no; 
					}				
				}				
			}
		}

		db_update('dh_applicant')->fields($app)->condition('a_id', $app_id )->execute();
		// Auto "Attended" system tag mirrors the attending checkbox (going forward).
		// Non-fatal: tagging must never break saving the application.
		if (function_exists('_dh_tag_mark_attended')) {
			try {
				$_ac = db_query("select a_center from dh_applicant where a_id=:a", array(':a' => $app_id))->fetchField();
				if (!empty($app['a_attended'])) {
					_dh_tag_mark_attended($app_id, $_ac, $user->uid);
				}
				else {
					_dh_tag_unmark_attended($app_id, $_ac, $user->uid);
					_dh_tag_unmark_all_groups($app_id, $_ac, $user->uid);
				}
			} catch (Exception $e) {
				watchdog('dh_tag', 'Auto-tag on application save failed for app @a: @m', array('@a' => $app_id, '@m' => $e->getMessage()), WATCHDOG_WARNING);
			}
		}
		$extra_id = db_query("select ae_id from dh_applicant_extra where ae_applicant=".$app_id)->fetchField();
		$app_course_id = db_query("select ac_id from dh_applicant_course where ac_applicant=".$app_id." limit 1")->fetchField();
		$app_attended_id = db_query("select aa_id from dh_applicant_attended where aa_applicant=".$app_id)->fetchField();
		$app_lc_id = db_query("select al_id from dh_applicant_lc where al_applicant=".$app_id)->fetchField();

	}
	else
	{
		$course_type = db_query("SELECT td_val3 FROM dh_course left join dh_type_detail on c_course_type=td_id where c_id=:c_id", array('c_id'=>arg(3)))->fetchField();

		if ($app['a_source'] <> 'Manual' )
			$app['a_status'] =  'Received';
		// A long course waits for the AT reviews (R-ATReview below): no confirmation number until it is really confirmed.
		elseif ($course_type <> 'LC')
		{
			$status_confirmed = db_query("select td_val1 from dh_type_detail where td_type='COURSE-SYSTEM-STATUS' and td_key='STATUS-CONFIRMED'")->fetchField();
			$new_conf_no = $new.db_query("select nextval1('".arg(3)."-$new')")->fetchField();
			$app['a_status'] =  $status_confirmed;
			$app['a_conf_no'] = $new_conf_no;
		}
		$app['a_center'] = arg(2);
		$app['a_course'] = arg(3);

		if ($course_type == 'LC')
			$app['a_status'] =  'R-ATReview';

		$app['a_created_by'] = $user->uid;
		$app['a_created'] = date('Y-m-d H:i:s');
		$centre_id = arg(2);
		$course_id = arg(3);
		$app_id = db_insert('dh_applicant')->fields($app)->execute();

		if ($course_type == 'LC')
			dh_send_letter('applicant', $app_id, 'Received' );
		else
			dh_send_letter('applicant', $app_id, $app['a_status'] );

	}

	// set referral
	set_referral( $app_id );


	/* Insert or update applicant_extra */
	if ( array_filter($app_ae) || $extra_id )
	{

		if ( trim($input['ae_ch_course_detail']) <> '' )
			$app_ae['ae_ch_course'] = 1;
		if ( trim($input['ae_ch_practice_detail']) <> '' )
			$app_ae['ae_ch_practice'] = 1;	

		if ( ($input['ae_pregnant_detail'] <> '') && (! in_array(strtolower($input['ae_pregnant_detail']), array("-", "no")) )) 
			$app_ae['ae_pregnant'] = 1;
		else
			$app_ae['ae_pregnant'] = 0;
		$app_ae['ae_updated_by'] = $user->uid;
		$app_ae['ae_updated'] = date('Y-m-d H:i:s');
		if ($extra_id > 0)
		{				
			db_update('dh_applicant_extra')->fields($app_ae)->condition('ae_id', $extra_id)->execute();
		}
		else
		{
			$app_ae['ae_applicant'] = $app_id;
			$app_ae['ae_created_by'] = $user->uid;
			db_insert('dh_applicant_extra')->fields($app_ae)->execute();				
		}
	}			
	/* Insert or update applicant_course */
	if ( $app['a_old'] )
	{
		if ($app_ac['ac_first_year'] == '') $app_ac['ac_first_year'] = 0;
		if ($app_ac['ac_last_year'] == '') $app_ac['ac_last_year'] = 0;
		if ($app_ac['ac_first_month'] == '') $app_ac['ac_first_month'] = 0;
		if ($app_ac['ac_last_month'] == '') $app_ac['ac_last_month'] = 0;
		if ($app_ac['ac_first_day'] == '') $app_ac['ac_first_day'] = 0;
		if ($app_ac['ac_last_day'] == '') $app_ac['ac_last_day'] = 0;

		$app_ac['ac_updated_by'] = $user->uid;
		$app_ac['ac_updated'] = date('Y-m-d H:i:s');
		if ($app_ac['ac_teen'] == '') $app_ac['ac_teen'] = 0;
		if ($app_ac['ac_10d'] == '') $app_ac['ac_10d'] = 0;
		if ($app_ac['ac_20d'] == '') $app_ac['ac_20d'] = 0;
		if ($app_ac['ac_30d'] == '') $app_ac['ac_30d'] = 0;
		if ($app_ac['ac_45d'] == '') $app_ac['ac_45d'] = 0;
		if ($app_ac['ac_60d'] == '') $app_ac['ac_60d'] = 0;
		if ($app_ac['ac_stp'] == '') $app_ac['ac_stp'] = 0;
		if ($app_ac['ac_spl'] == '') $app_ac['ac_spl'] = 0;
		if ($app_ac['ac_tsc'] == '') $app_ac['ac_tsc'] = 0;
		if ($app_ac['ac_service'] == '') $app_ac['ac_service'] = 0;
		if ($app_ac['ac_teacher'] == '') $app_ac['ac_teacher'] = 0;

		if ($app_course_id > 0)
		{				
			db_update('dh_applicant_course')->fields($app_ac)->condition('ac_id', $app_course_id)->execute();
		}
		else
		{
			$app_ac['ac_applicant'] = $app_id;
			$app_ac['ac_created_by'] = $user->uid;
			db_insert('dh_applicant_course')->fields($app_ac)->execute();				
		}
	}
	else
	{
		if ($app_course_id > 0)
		{
			db_delete('dh_applicant_course')->condition('ac_id', $app_course_id)->execute();
		}
	}

  $trigger_letter_reco = False;
  $trigger_letter_area = False;
  $prev_reco = $prev_area = '';   // the former teachers, when changed during the review

	if ( isset($app_al) )
	{
		if (!$app_al['al_relationship'])
		{
			$app_al['al_relationship_lifelong'] = null;
			$app_al['al_spouse_name'] = null;
			$app_al['al_relation_harmonious'] = null;
			$app_al['al_spouse_approve'] = null;
			$app_al['al_spouse_meditator'] = null;
			$app_al['al_spouse_other_technique'] = null;
		}
		if ( $app_al['al_left_course_details'] <> '' )
			$app_al['al_left_course'] = 1;
		else
			$app_al['al_left_course'] = 0;

		if ( $app_al['al_reduce_practice_details'] <> '' )
			$app_al['al_reduce_practice'] = 1;
		else
			$app_al['al_reduce_practice'] = 0;

		if ( $app_al['al_personal_tragedy_details'] <> '' )
			$app_al['al_personal_tragedy'] = 1;
		else
			$app_al['al_personal_tragedy'] = 0;

		if ( $app_al['al_difficulty_details'] <> '' )
			$app_al['al_difficulty'] = 1;
		else
			$app_al['al_difficulty'] = 0;

		if ( $app_al['al_special_req_details'] <> '' )
			$app_al['al_special_req'] = 1;
		else
			$app_al['al_special_req'] = 0;

		if ($app_al['al_at_year'] == '')
			$app_al['al_at_year'] = null;


		if ($app_lc_id > 0)
		{
			$t_row = db_query("select al_recommending, al_area_at from dh_applicant_lc where al_id=$app_lc_id")->fetchAssoc();
			if (($t_row['al_recommending'] <> $app_al['al_recommending']) && ($old_status == 'R-ATReview'))
			{
				$trigger_letter_reco = True;
				$prev_reco = trim((string) $t_row['al_recommending']);   // the student is told (below)
			}
			if (($t_row['al_area_at'] <> $app_al['al_area_at'])  && ($old_status == 'A-ATReview'))
			{
				$trigger_letter_area = True;		
				$prev_area = trim((string) $t_row['al_area_at']);
			}
			db_update('dh_applicant_lc')->fields($app_al)->condition('al_id', $app_lc_id)->execute();
		}
		else
		{
			$app_al['al_applicant'] = $app_id;
			db_insert('dh_applicant_lc')->fields($app_al)->execute();
			$trigger_letter_reco = True;	
		}

	}

	// The seat before this save, for the Room log line (Room Board change log; dh_room_log_change in room-board.inc).
	$room_before = $app_id ? db_query("select aa_section, aa_acco from dh_applicant_attended where aa_applicant = :a", array(':a' => $app_id))->fetchAssoc() : FALSE;
	$room_was = array($room_before ? $room_before['aa_section'] : '', $room_before ? $room_before['aa_acco'] : '');

	if ($input['attending'])
	{
		if ($app_aa['aa_acco'] == '')
		{
			/* Nothing was selected, so retain old value */
			unset($app_aa['aa_acco']);
			unset($app_aa['aa_section']);

		}
		//print_r( $app_aa['aa_left_on'] ) ;
		if ($app_aa['aa_left'])
		{
			// Course day + time from the form (dh_left_on_from_input). Not usable = keep what was saved (never a broken date).
			$left_on = dh_left_on_from_input($input, $course_id, $app_id);
			if ($left_on !== '')
				$app_aa['aa_left_on'] = $left_on;
			else
				unset($app_aa['aa_left_on']);
		}
		else
			unset($app_aa['aa_left_on']);

		/* "Cell No Fixed?" with no Cell No is meaningless: the blank ends up in the
		   reserved list in generate_cell_list() and used to hang the cell-list
		   page. Refuse the flag rather than storing it, and say why. */
		$aa_cell_val = isset($app_aa['aa_cell']) ? trim($app_aa['aa_cell']) : '';
		if (isset($input['aa_cell_fixed']) && ($input['aa_cell_fixed']) && ($aa_cell_val !== ''))
			$app_aa['aa_cell_fixed'] = 1;
		else
		{
			if (isset($input['aa_cell_fixed']) && ($input['aa_cell_fixed']) && ($aa_cell_val === ''))
				drupal_set_message(t('"Cell No Fixed?" was not saved because no Cell No was entered.'), 'warning');
			$app_aa['aa_cell_fixed'] = 0;
		}

		$app_aa['aa_updated_by'] = $user->uid;
		$app_aa['aa_updated'] = date('Y-m-d H:i:s');
		$app_aa['aa_chowky'] = $app_aa['aa_chair'] = $app_aa['aa_backrest'] = 0;
		if ($input['special'] == 'chowky')
			$app_aa['aa_chowky'] = 1;
		if ($input['special'] == 'chair')
			$app_aa['aa_chair'] = 1;
		if ($input['special'] == 'backrest')
			$app_aa['aa_backrest'] = 1;

		if ($app_attended_id > 0)
		{
			/* A change that moves the student to the other grid (main <-> chowky /
			   chair), or to another group, gives a new seat at the top of the new
			   grid, as the Zero-Day popup does. Keeping the old seat could put the
			   student on a seat another student uses, which hides one of them. */
			$prev = db_query("select aa_chowky, aa_chair, aa_group from dh_applicant_attended where aa_id = :id", array(':id' => $app_attended_id))->fetchAssoc();
			$new_group = isset($app_aa['aa_group']) ? $app_aa['aa_group'] : $prev['aa_group'];
			$app_aa = array_merge($app_aa, dh_seat_moved_fields($app_id, $course_id, $app['a_gender'], $prev,
				($app_aa['aa_chowky'] || $app_aa['aa_chair']), $new_group));
			db_update('dh_applicant_attended')->fields($app_aa)->condition('aa_id', $app_attended_id)->execute();
		}
		else
		{
			// First seat of a new top row of the student's grid (seating plan only;
			// the group-wise plan seats new students itself when it loads).
			$app_aa = array_merge($app_aa, dh_seat_reseat_fields($app_id, $course_id, $app['a_gender'],
				($app_aa['aa_chowky'] || $app_aa['aa_chair']), TRUE, NULL));

			$app_aa['aa_applicant'] = $app_id;
			$app_aa['aa_created_by'] = $user->uid;
			db_insert('dh_applicant_attended')->fields($app_aa)->execute();
		}
		if (isset($app_aa['aa_acco']))   // a room was chosen in the form (empty = the old one is kept)
			dh_room_log_change($centre_id, $app_id, $room_was[0], $room_was[1], isset($app_aa['aa_section']) ? $app_aa['aa_section'] : '', $app_aa['aa_acco'], $user->uid);
	}
	elseif(!$app_aa['aa_left'])
	{
		db_query("delete from dh_applicant_attended where aa_applicant=".$app_id);
		dh_room_log_change($centre_id, $app_id, $room_was[0], $room_was[1], '', '', $user->uid);   // not attending: the seat is gone
	}

  if ( isset($form_state['storage']) && isset($form_state['storage']['file']) )
  {
    $file = $form_state['storage']['file'];
    $image = image_load($file->uri);
    image_scale($image, 800);
    image_save($image);

    $temp = pathinfo($file->filename);
    $ext = $temp['extension'];
    unset($form_state['storage']['file']);
    $fname = $file->uri;

    $out_photo_uri = "private://photo-id/".$centre_id."/".$course_id."/app-".$app_id.".".$ext;

    $ret = s3_put_file(variable_get('s3_bucket_name', ''), drupal_realpath($fname), str_replace("private://", '', $out_photo_uri) );
    if (!$ret['success'])
      watchdog('S3ImagePut', $ret['message']);

    db_update('dh_applicant')->fields(array('a_photo' => $out_photo_uri))->condition('a_id', $app_id)->execute();
  }


		//drupal_set_message("Applicant data updated!");
	create_application_pdf($app_id);

  if ($trigger_letter_reco)
    dh_send_letter('r-teacher', $app_id, 'R-ATReview' );
  if ($trigger_letter_area)
    dh_send_letter('a-teacher', $app_id, 'A-ATReview' );
  // A teacher changed during the review: tell the student who reviews it now (inc/letter-protect.inc).
  dh_lc_edit_teacher_letters($app_id, $prev_reco, $prev_area);


	//drupal_goto("zero-day");
	//$return_url = $input['return'];
	$return_url = "zero-day/$centre_id/$course_id";
	if ($_SESSION['lasturi'] <> '')
		$return_url = $_SESSION['lasturi'];
	//drupal_set_message($_SESSION['lasturi']);
	$temp = parse_url($return_url);
	$qry = array();
	if (isset($temp['query']))
		parse_str($temp['query'], $qry);
	if ( strstr($temp['path'], "search-app") || (strstr($temp['path'], "search-course")) )
	{
		drupal_goto("course/$centre_id/$course_id");
		//drupal_goto("search-course/$centre_id/$course_id", array('query' => array('s' => '', 't' => '', 'g' => '')));		
	}
	else
		drupal_goto($temp['path'], array('query' => $qry ));
	if($ajax <> '')
	{
		if ($add)
			$msg = "Conf No $new_conf_no created successfully!";
		else
			$msg = implode(' ', array_filter(array(trim($app['a_f_name']), trim($app['a_m_name']), trim($app['a_l_name'])), 'strlen'))." details updated successfully";
		// Tell the browser to close the modal.
		$form_state['ajax_commands'][] = ctools_modal_command_dismiss();

		// Tell the browser to replace the old link with the new one.
		//$form_state['ajax_commands'][] = ajax_command_replace('#replace-me', dh_applicant_attended($course_id));	
		$form_state['ajax_commands'][] = ctools_ajax_command_redirect("/zero-day/$centre_id/$course_id");	
		$form_state['ajax_commands'][] = ctools_modal_command_display(t('Message'), $msg);

	}
 
}


function app_delete( $id )
{
	global $user; 
	$temp = db_query("select a_center, CONCAT_WS(' ', NULLIF(TRIM(a_f_name),''), NULLIF(TRIM(a_m_name),''), NULLIF(TRIM(a_l_name),'')) as 'name' from dh_applicant where a_id=$id");
	$row = $temp->fetchAssoc();
	$fields = array();
	$fields['l_center'] = $row['a_center'];
	$fields['l_module'] = 'Applicant';
	$fields['l_identifier'] = $id;
	$fields['l_event'] = 'Deleted';
	$fields['l_msg'] = 'Applicant '.$row['name']." ($id) Deleted";
	$fields['l_user'] = $user->uid;
	db_insert('dh_log')->fields( $fields )->execute();

	$q = "delete from dh_applicant_course where ac_applicant=$id";
	db_query($q);
	$q = "delete from dh_applicant_lc where al_applicant=$id";
	db_query($q);
	$q = "delete from dh_applicant_extra where ae_applicant=$id";
	db_query($q);
	$q = "delete from dh_applicant where a_id=$id";
	db_query($q);
}

function send_at_email()
{
    $app_id = arg(1);
    $out['status'] = 'Failed';
    $out['msg'] = '';
    $status = db_query("select a_status from dh_applicant where a_id=$app_id")->fetchField();
    if ($status == "R-ATReview")
    {
        $ret = dh_send_letter('r-teacher', $app_id, 'R-ATReview' );
        if ( isset($ret['error']) )
            $out['msg'] = 'Failed! '.$ret['error'];
        else
        {
            $out['status'] = 'OK';
            $out['msg'] = 'Success! Sent RecoAT Email';
        }
    }
    elseif ($status == "A-ATReview")
    {
        $ret = dh_send_letter('a-teacher', $app_id, 'A-ATReview' );
        if ( isset($ret['error']) )
            $out['msg'] = 'Failed! '.$ret['error'];
        else
        {
            $out['status'] = 'OK';
            $out['msg'] = 'Success! Sent AreaT Email';
        }
    }
    else
    {
        $out['msg'] = 'Failed! application is not R-ATReview or A-ATReview';
    }

    drupal_json_output($out);
    exit;
}

// The referral an application matches now (0 = none). The shared rule (dh_referral_match_sql) runs against each
// referral's typed details (r.r_*) OR its linked student's current details (s.s_*), among referrals that are not
// deleted and are global or for the application's centre. When several match: keep the current one if it still
// matches, then by what matched (PAN, Aadhaar, National ID, Passport, then name), then the oldest. Writes nothing.
function dh_referral_pick($app_id)
{
	$res = db_query("select a_f_name, a_l_name, a_center, a_email, a_phone_mobile, a_passport, a_voter_id, a_pancard, a_aadhar, a_referral
		from dh_applicant where a_id = :a_id", array(':a_id' => $app_id))->fetchAssoc();
	if (!$res)
		return 0;
	$who = dh_referral_who($res, 'a_');
	$typed = dh_referral_match_sql($who, 'r.r_', 'rt');
	if (!$typed)
		return 0;                                    // nothing to match on (the linked side would use the same details)
	$linked = dh_referral_match_sql($who, 's.s_', 'rs');
	$args = $typed[1] + $linked[1] + array(':centre' => (int) $res['a_center'], ':current' => (int) $res['a_referral']);
	$order = '';
	if ($typed[2] !== '')
	{
		$order = 'least(' . $typed[2] . ', ' . $linked[2] . '), ';
		$args += $typed[3] + $linked[3];
	}
	return (int) db_query("select r.r_id from dh_referral r left join dh_student s on s.s_id = r.r_student
		where r.r_deleted = 0 and r.r_center in (0, :centre) and (" . $typed[0] . ' or ' . $linked[0] . ")
		order by (r.r_id = :current) desc, {$order}r.r_id limit 1", $args)->fetchField();
}

function set_referral( $app_id )
{
	// Store the referral this application matches now (dh_referral_pick); no match clears the flag.
	$cur = db_query('select a_referral from dh_applicant where a_id = :a', array(':a' => $app_id))->fetchField();
	if ($cur === FALSE)
		return;
	$referral = dh_referral_pick($app_id);
	if ($referral <> (int) $cur)
		db_query("update dh_applicant set a_referral = :r where a_id = :a", array(':r' => $referral, ':a' => $app_id));
}




/* The Application Mode choices of the application form. 'DhammaReg' (the old-system import) is offered only to an
   application that already has it: staff cannot pick it for a new application, and an imported one keeps its value. */
function dh_application_mode_options($current = '')
{
	$modes = db_query("select td_val1, td_val3 from dh_type_detail where td_key = 'APPLICATION-MODE' and (td_val1 <> 'DhammaReg' or :cur = 'DhammaReg') order by td_val1",
		array(':cur' => (string) $current))->fetchAllKeyed();
	$modes[''] = 'Choose';
	return $modes;
}
