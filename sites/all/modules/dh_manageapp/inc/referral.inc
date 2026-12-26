<?php

function dh_referral_form($form, &$form_state, $edit_data = array()) 
{	
  global $user;
  	drupal_add_library('system', 'ui.autocomplete');
	drupal_add_js(drupal_get_path('module', 'dh_manageapp').'/js/location-common.js');  	
    drupal_add_js(drupal_get_path('module', 'dh_manageapp').'/js/manageapp.js');
    drupal_add_css(drupal_get_path( 'module', 'dh_manageapp').'/css/manageapp.css');
    drupal_add_css(drupal_get_path('module', 'dh_manageapp').'/css/select2.min.css');
  drupal_add_js(drupal_get_path('module', 'dh_manageapp').'/js/select2.min.js');

    if(arg(0) == 'center-referral')
		$center_id = arg(1);
	else
		$center_id = 0;

  $at_referral = false;
  $at_id = 0;
  $at_return = '';
  if(arg(0) == 'at-portal')
  {
    $at_referral = true;
    $at_id = _dh_referral_at_teacher_id();
    // Opened from a course's applicant list (details filled in): go back there afterwards.
    if (!empty($edit_data['s_course']))
      $at_return = 'at-portal/my-course/'.(int) $edit_data['s_course'].'/applicants';
    elseif (arg(2) == 'edit')
      $at_return = 'at-portal/my-referral';
    $form['at_return'] = array('#type' => 'value', '#value' => $at_return);
  }

	if ($center_id)
		$form['b'] = array('#markup' => '<h3>'.l("Back to Dashboard", "centre/".arg(1))."&nbsp|&nbsp".l("Back to Center Referral List", "center-referral/".arg(1)).'</h3>');
  elseif($at_referral)
    $form['b'] = array('#markup' => '<h2>'.(arg(2) == 'edit' ? t('Edit Referral') : t('Add Referral')).'</h2>'
      .($at_return ? '<p>'.l(arg(2) == 'edit' ? t('← Back to My Referrals') : t('← Back to the applicant list'), $at_return).'</p>' : ''));
 	else
 		$form['b'] = array('#markup' => '<h3>'.l("Back to Dashboard", "centre/".arg(1))."&nbsp|&nbsp".l("Back to Referral List", "referral/".arg(1)).'</h3>');
 	

	$add = 0;
  if(arg(2) == 'add')
    $add = 1;
 

	$group = 'Personal Information';

	$form['#attributes'] = array('class' => array('container-inline')); 

	$form[$group] = array(
		'#type' => 'fieldset',
		'#title' => 'Personal Information', 
		'#collapsible' => true,
		'#collapsed' => false,
	);

	$form[$group]['s_f_name'] = array(
		'#title' => 'First Name',
		'#type' => 'textfield',
		'#size' => '30',
		'#weight' => 1, 
		'#default_value' => isset($edit_data['s_f_name'])?$edit_data['s_f_name']:'',
		'#required' => 1,
		'#maxlength' => 50,
	);

	$form[$group]['s_m_name'] = array(
		'#title' => 'Middle Name',
		'#type' => 'textfield',
		'#size' => '30',
		'#weight' => 2,
		'#default_value' => isset($edit_data['s_m_name'])?$edit_data['s_m_name']:'',
		'#maxlength' => 50,
	);

	$form[$group]['s_l_name'] = array(
		'#title' => 'Last Name',
		'#type' => 'textfield',
		'#size' => '30',
		'#weight' => 3, 
		'#default_value' => isset($edit_data['s_l_name'])?$edit_data['s_l_name']:'',
		'#required' => 1,
		'#maxlength' => 50,
	);
	if (!empty($edit_data['r_student']) && ($line = dh_referral_link_summary($edit_data['r_student'])) !== '')
		$form[$group]['ref_link_line'] = array('#markup' => '<p class="ref-link-line" style="clear:both;margin:4px 0 8px;font-weight:600">' . $line . '</p>', '#weight' => 3.5);

	$form[$group]['s_gender'] = array(
		'#title' => 'Gender',
		'#type' => 'radios',
		'#options' => array("M" => 'Male', 'F' => 'Female')  , 
		'#default_value' => isset($edit_data['s_gender'])?$edit_data['s_gender']:'M',
		'#weight' => 4,
		'#required' => 1 , 
		'#suffix' => '',
		);

	$form[$group]['s_dob'] = array(
		'#title' => 'Date of Birth',
		'#type' => 'date_popup',
		'#size' => '20',
		'#weight' => 5, 
		'#default_value' => isset($edit_data['s_dob'])?$edit_data['s_dob']:'',
		'#date_format' => 'Y-m-d',
		'#datepicker_options' => array(
    		'maxDate' => 0,
    		'#required' => 1, 
    		'dateFormat' => date_popup_format_to_popup('Y-m-d'),
    	),
    	'#date_year_range' => '-100:-10',
    	'#date_label_position' => 'above',
		'#theme_wrappers' => array('date_popup'),
		'#suffix' => '',
	);


	$form[$group]['s_phone_home'] = array(
		'#title' => 'Phone (Home)',
		'#type' => 'textfield',
		'#size' => '20',
		'#weight' => 12, 
		'#default_value' => isset($edit_data['s_phone_home'])?$edit_data['s_phone_home']:'',
		'#required' => 0,
		'#maxlength' => 20,
	);
	
	$form[$group]['s_phone_office'] = array(
		'#title' => 'Phone (Office)',
		'#type' => 'textfield',
		'#size' => '20',
		'#weight' => 13, 
		'#default_value' => isset($edit_data['s_phone_office'])?$edit_data['s_phone_office']:'',
		'#required' => 0,
		'#maxlength' => 20,
	);

	$form[$group]['s_phone_mobile'] = array(
		'#title' => 'Mobile (without country code)',
		'#type' => 'textfield', 
		'#size' => '20', 
		'#weight' => 14, 
		'#default_value' => isset($edit_data['s_phone_mobile'])?$edit_data['s_phone_mobile']:'',
		'#required' => 0,
		'#maxlength' => 15,
	);

	$form[$group]['s_email'] = array(
		'#title' => 'Email',
		'#type' => 'textfield',
		'#size' => '20',
		'#weight' => 15, 
		'#default_value' => isset($edit_data['s_email'])?$edit_data['s_email']:'',
		'#required' => 0,
		'#maxlength' => 50,
	);

	$form[$group]['s_education'] = array(
		'#title' => 'Education',
		'#type' => 'textfield',
		'#size' => '20',
		'#weight' => 15.1, 
		'#default_value' => isset($edit_data['s_education'])?$edit_data['s_education']:'',
		'#required' => 0,
		'#maxlength' => 25,
	);

	$form[$group]['s_occupation'] = array(
		'#title' => 'Occupation',
		'#type' => 'textfield',
		'#size' => '20',
		'#weight' => 15.2, 
		'#default_value' => isset($edit_data['s_occupation'])?$edit_data['s_occupation']:'',
		'#required' => 0,
		'#maxlength' => 50,
	);

	$form[$group]['s_company'] = array(
		'#title' => 'Company',
		'#type' => 'textfield',
		'#size' => '20',
		'#weight' => 15.3, 
		'#default_value' => isset($edit_data['s_company'])?$edit_data['s_company']:'',
		'#required' => 0,
		'#maxlength' => 50,
	);

	$form[$group]['s_department'] = array(
		'#title' => 'Dept',
		'#type' => 'textfield',
		'#size' => '20',
		'#weight' => 15.4, 
		'#default_value' => isset($edit_data['s_department'])?$edit_data['s_department']:'',
		'#required' => 0,
		'#maxlength' => 50,
	);

	$form[$group]['s_designation'] = array(
		'#title' => 'Designation',
		'#type' => 'textfield',
		'#size' => '20',
		'#weight' => 15.5, 
		'#default_value' => isset($edit_data['s_designation'])?$edit_data['s_designation']:'',
		'#required' => 0,
		'#maxlength' => 50,
	);


	$form[$group]['s_address'] = array(
		'#title' => 'Address',
		'#type' => 'textarea',  
		'#default_value' => isset($edit_data['s_address'])?$edit_data['s_address']:'',
		'#rows' => 3, 
		'#weight' => 20,
		'#required' => 0,
		'#suffix' => '',
		'#maxlength' => 200,
	); 

	$form[$group]['s_zip'] = array(
		'#title' => 'Zip',
		'#type' => 'textfield',
		'#size' => '20',
		'#weight' => 25, 
		'#default_value' => (isset($edit_data['s_zip']))?$edit_data['s_zip']:'',
		'#maxlength' => 20,
	);

	$form[$group]['s_country'] = array(
		'#title' => 'Country',
		'#type' => 'textfield',
		'#size' => '20',
		'#weight' => 26, 
		'#default_value' => isset($edit_data['s_country'])?$edit_data['s_country']:'',
		'#required' => 0,
		'#maxlength' => 5,
	);

	$city_name = '';
	if (!empty($edit_data))
	{
		if ((isset($edit_data['s_city'])) && ($edit_data['s_city'] <> ''))
			$city_name = db_query("select c_name from dh_city where c_id='".$edit_data['s_city']."'")->fetchField();
	}

	$form[$group]['s_state'] = array(
		'#title' => 'State',
		'#type' => 'textfield',
		'#size' => '20',
		'#weight' => 27, 
		'#default_value' => isset($edit_data['s_state'])?$edit_data['s_state']:'',
		'#required' => 0,
		'#maxlength' => 5,
	);

	$form[$group]['s_city'] = array(
		'#title' => 'City',
		'#type' => 'textfield',
		'#size' => '20',
		'#weight' => 28, 
		// On "add" a city is there only when the form opens with an application's details
		// (?aid=): the city's name, or else the city the applicant typed (a_city_str).
		'#default_value' => $add ? ($city_name <> '' ? $city_name : (isset($edit_data['s_city_str']) ? $edit_data['s_city_str'] : '')) : $city_name,
		'#description' => isset($edit_data['s_city'])?$edit_data['s_city']:'',
		'#maxlength' => 100,
	);
	
	$form[$group]['s_pancard'] = array(
		'#title' => 'Pancard',
		'#type' => 'textfield',
		'#size' => '20',
		'#weight' => 29, 
		'#default_value' => isset($edit_data['s_pancard'])?$edit_data['s_pancard']:'',
		'#required' => 0,
		'#maxlength' => 20
	);

	$form[$group]['s_aadhar'] = array(
		'#title' => 'Aadhar',
		'#type' => 'textfield',
		'#size' => '20',
		'#weight' => 29.1, 
		'#default_value' => isset($edit_data['s_aadhar'])?$edit_data['s_aadhar']:'',
		'#required' => 0,
		'#maxlength' => 20
	);

	$form[$group]['s_voter_id'] = array(
		'#title' => 'National ID',
		'#type' => 'textfield',
		'#size' => '20',
		'#weight' => 29.2, 
		'#default_value' => isset($edit_data['s_voter_id'])?$edit_data['s_voter_id']:'',
		'#required' => 0,
		'#maxlength' => 20
	);

	$form[$group]['s_passport'] = array(
		'#title' => 'Passport',
		'#type' => 'textfield',
		'#size' => '20',
		'#weight' => 29.3, 
		'#default_value' => isset($edit_data['s_passport'])?$edit_data['s_passport']:'',
		'#required' => 0,
		'#maxlength' => 20
	);

  
	$group = 'Referral Information';

	$form[$group] = array(
		'#type' => 'fieldset',
		'#title' => 'Referral Information',
		'#collapsible' => true,
		'#collapsed' => false,
	);



	$form[$group]['r_listed_hint'] = array(
		'#markup' => '<div class="ref-listed-hint">'.t('Listed for: tick at least one').' <span class="form-required" title="'.t('This field is required.').'">*</span></div>',
		'#weight' => 12.9,
	);

	$form[$group]['r_listed_10d'] = array(
		'#title' => '&nbsp;10-Day',
		'#type' => 'checkbox',
		'#default_value' => isset($edit_data['r_listed_10d'])?$edit_data['r_listed_10d']:'0',
		'#weight' => 13,
	);

	$form[$group]['r_listed_stp'] = array(
		'#title' => '&nbsp;STP',
		'#type' => 'checkbox',
		'#default_value' => isset($edit_data['r_listed_stp'])?$edit_data['r_listed_stp']:'0',
		'#weight' => 14,
	);

	$form[$group]['r_listed_spl'] = array(
		'#title' => '&nbsp;10D-SPL',
		'#type' => 'checkbox',
		'#default_value' => isset($edit_data['r_listed_stp'])?$edit_data['r_listed_spl']:'0', 
		'#weight' => 14.1,
	);

	$form[$group]['r_listed_20d'] = array(
		'#title' => '&nbsp;20-Day',
		'#type' => 'checkbox',
		'#default_value' => isset($edit_data['r_listed_20d'])?$edit_data['r_listed_20d']:'0',
		'#weight' => 15,
	);

	$form[$group]['r_listed_30d'] = array(
		'#title' => '&nbsp;30-Day',
		'#type' => 'checkbox',
		'#default_value' => isset($edit_data['r_listed_30d'])?$edit_data['r_listed_30d']:'0',
		'#weight' => 16,
	);

	$form[$group]['r_listed_45d'] = array(
		'#title' => '&nbsp;45-Day',
		'#type' => 'checkbox',
		'#default_value' => isset($edit_data['r_listed_45d'])?$edit_data['r_listed_45d']:'0',
		'#weight' => 17,
	);

	$form[$group]['r_listed_60d'] = array(
		'#title' => '&nbsp;60-Day',
		'#type' => 'checkbox',
		'#default_value' => isset($edit_data['r_listed_60d'])?$edit_data['r_listed_60d']:'0',
		'#weight' => 18,
	);

	$form[$group]['r_listed_tsc'] = array(
		'#title' => '&nbsp;TSC',
		'#type' => 'checkbox',
		'#default_value' => isset($edit_data['r_listed_tsc'])?$edit_data['r_listed_tsc']:'0',
		'#weight' => 19,
	);

	$form[$group]['r_listed_10d_seva'] = array(
		'#title' => '&nbsp;10-day Seva',
		'#type' => 'checkbox',
		'#default_value' => isset($edit_data['r_listed_10d_seva'])?$edit_data['r_listed_10d_seva']:'0',
		'#weight' => 20,
	);

	$form[$group]['r_listed_lc_seva'] = array(
		'#title' => '&nbsp;LC Seva',
		'#type' => 'checkbox',
		'#default_value' => isset($edit_data['r_listed_lc_seva'])?$edit_data['r_listed_lc_seva']:'0',
		'#weight' => 21,
	);

	$form[$group]['r_listed_longseva'] = array(
		'#title' => '&nbsp;Long-term Seva',
		'#type' => 'checkbox',
		'#default_value' => isset($edit_data['r_listed_longseva'])?$edit_data['r_listed_longseva']:'0',
		'#weight' => 22,
	);

    $form[$group]['checkall'] = array(
    	'#type' => 'checkbox',
    	'#title' => t('All'),
    	'#attributes' => array('onclick' => 'checkUncheckAll(this);'),
    	'#weight' => 23,
    );

    if (!$center_id)
    {
        $form[$group]['r_special'] = array(
            '#title' => '<br>List Type',
            '#type' => 'radios',
            '#options' => array("0" => 'Referral List', '1' => 'Special List')  ,
            '#default_value' => isset($edit_data['r_special'])?$edit_data['r_special']:'0',
            '#weight' => 23.01,
            '#required' => 1 ,
        );
    }

    $form[$group]['r_start'] = array(
    	'#title' => 'Start Date',
    	'#type' => 'date_popup',
    	'#size' => '20',
    	'#weight' => 23.1, 
		'#default_value' => isset($edit_data['r_start'])?$edit_data['r_start']:'',
		'#date_format' => 'Y-m-d',
		'#required' => 1,
		'#datepicker_options' => array(
    		'maxDate' => 0, 
    		'dateFormat' => date_popup_format_to_popup('Y-m-d'),
    		'#required' => 1,
    	),
    	'#date_year_range' => '-50:0',
    	'#date_label_position' => 'above',
		'#theme_wrappers' => array('date_popup'),
		'#suffix' => '',
	);

    $form[$group]['r_end'] = array(
    	'#title' => 'End Date',
    	'#type' => 'date_popup',
    	'#size' => '20',
    	'#weight' => 23.2, 
		'#default_value' => isset($edit_data['r_end'])?$edit_data['r_end']:'',
		'#date_format' => 'Y-m-d',
		'#required' => 1,
		'#datepicker_options' => array(
    		'maxDate' => "+2Y",
    		'dateFormat' => date_popup_format_to_popup('Y-m-d'),
    		'#required' => 1,
    	),
    	'#date_year_range' => '0:+2',
    	'#date_label_position' => 'above',
		'#theme_wrappers' => array('date_popup'),
		'#suffix' => '',
	);
  
    $form[$group]['r_reason'] = array(
    	'#title' => 'Referral Reason/Remarks',
    	'#type' => 'textarea',  
	  	'#default_value' => isset($edit_data['r_reason'])?$edit_data['r_reason']:'',
	  	'#rows' => 3,
	  	'#weight' => 24,
	  	'#required' => 1, 
		'#suffix' => '',
	);
  
  if($center_id)
  {
    $form[$group]['r_listed_by'] = array(
      '#title' => 'Referred By',
      '#type' => 'textarea',
      '#default_value' => isset($edit_data['r_listed_by'])?$edit_data['r_listed_by']:'',
      '#rows' => 3,
      '#weight' => 25,
      '#required' => 1,
      '#suffix' => '',
      '#maxlength' => 200,
    );
  }
  elseif($at_id)
  {
    $form[$group]['r_teacher'] = array(
      '#type' => 'hidden',
      '#value' => $at_id,
    );
  }
  else
  {
    $at_required = 1;
    if(!$add && !isset($edit_data['r_teacher']) )
      $at_required = 0;

    $options_t = db_query("select t_id as 'at-id', CONCAT(t_f_name, ' ', t_l_name, ' (', t_code, ')') as 'area' from dh_teacher where t_status='Active' order by t_f_name, t_l_name")->fetchAllKeyed();
    $options_t[''] = 'Select Referring AT';
    $form[$group]['r_teacher'] = array(
      '#type' => 'select',
      '#options' => $options_t,
      '#title' => 'Referring AT',
      '#default_value' => isset($edit_data['r_teacher'])?$edit_data['r_teacher']:'',
      '#weight' => 25.5,
      '#required' => $at_required,
    );
  }

  $course_center_required = 1;
  if(!$add && !isset($edit_data['r_course_center']) )
    $course_center_required = 0;

  $form[$group]['r_course_center'] = array(
    '#title' => 'Referral Center',
    '#description' => 'Name of the center in which in which incident happened',
    '#type' => 'textfield',
    '#default_value' => isset($edit_data['r_course_center'])?$edit_data['r_course_center']:'',
    '#weight' => 25.6,
    '#maxlength' => 200,
    '#required' => $course_center_required,
  );


  $course_type_required = 1;
  if(!$add && !isset($edit_data['r_course_type']) )
    $course_type_required = 0;

  $options_course_type = db_query("select td_id, td_val1 FROM dh_type_detail where td_type='course-type';")->fetchAllKeyed();
  $options_course_type[''] = 'Select Course Type';
  $form[$group]['r_course_type'] = array(
    '#type' => 'select',
    '#options' => $options_course_type,
    '#title' => 'Course Type',
    '#default_value' => isset($edit_data['r_course_type'])?$edit_data['r_course_type']:'',
    '#weight' => 25.7,
    '#required' => $course_type_required,
  );

  $course_start_required = 1;
  if(!$add && !isset($edit_data['r_course_start']) )
    $course_start_required = 0;

	$form[$group]['r_course_start'] = array(
		'#title' => 'Course Start Date',
		'#type' => 'date_popup',
		'#size' => '20',
		'#weight' => 25.8,
		'#default_value' => isset($edit_data['r_course_start'])?$edit_data['r_course_start']:'',
		'#date_format' => 'Y-m-d',
		'#required' => 1,
		'#datepicker_options' => array(
			'maxDate' => 0,
			'dateFormat' => date_popup_format_to_popup('Y-m-d'),
			'#required' => 1,
		),
		'#date_year_range' => '-50:0',
		'#date_label_position' => 'above',
		'#theme_wrappers' => array('date_popup'),
		'#required' => $course_start_required,
	);

  	$group = 'Course Info';
	$form[$group] = array(
		'#type' => 'fieldset',
		'#title' => 'Course Information',
		'#collapsible' => true,
		'#collapsed' => false,
	);

	$form[$group]['sci_teen'] = array(
		'#title' => 'Teenagers',
		'#type' => 'textfield',
		'#size' => '5',
		'#weight' => 59, 
		'#default_value' => isset($edit_data['sci_teen'])?$edit_data['sci_teen']:'0',
		'#required' => 0,
		'#maxlength' => 3,
	);

	$form[$group]['sci_10d'] = array(
		'#title' => '10 Day',
		'#type' => 'textfield',
		'#size' => '5',
		'#weight' => 60, 
		'#default_value' => isset($edit_data['sci_10d'])?$edit_data['sci_10d']:'0',
		'#required' => 0,
		'#maxlength' => 3,
	);

	$form[$group]['sci_stp'] = array(
		'#title' => 'STP',
		'#type' => 'textfield',
		'#size' => '5',
		'#weight' => 61, 
		'#default_value' => isset($edit_data['sci_stp'])?$edit_data['sci_stp']:'0',
		'#required' => 0,
		'#maxlength' => 2,
	);

	$form[$group]['sci_spl'] = array(
		'#title' => 'Special',
		'#type' => 'textfield',
		'#size' => '5',
		'#weight' => 62, 
		'#default_value' => isset($edit_data['sci_spl'])?$edit_data['sci_spl']:'0',
		'#required' => 0,
		'#maxlength' => 2,
	);

	$form[$group]['sci_20d'] = array(
		'#title' => '20 Day',
		'#type' => 'textfield',
		'#size' => '5',
		'#weight' => 63, 
		'#default_value' => isset($edit_data['sci_20d'])?$edit_data['sci_20d']:'0',
		'#required' => 0,
		'#maxlength' => 2,
	);

	$form[$group]['sci_30d'] = array(
		'#title' => '30 Day',
		'#type' => 'textfield',
		'#size' => '5',
		'#weight' => 64, 
		'#default_value' => isset($edit_data['sci_30d'])?$edit_data['sci_30d']:'0',
		'#required' => 0,
		'#maxlength' => 2,
	);

	$form[$group]['sci_45d'] = array(
		'#title' => '45 Day',
		'#type' => 'textfield',
		'#size' => '5',
		'#weight' => 65, 
		'#default_value' => isset($edit_data['sci_45d'])?$edit_data['sci_45d']:'0',
		'#required' => 0,
		'#maxlength' => 2,
	);

	$form[$group]['sci_60d'] = array(
		'#title' => '60 Day',
		'#type' => 'textfield',
		'#size' => '5',
		'#weight' => 66, 
		'#default_value' => isset($edit_data['sci_60d'])?$edit_data['sci_60d']:'0',
		'#required' => 0,
		'#maxlength' => 2
	);

	$form[$group]['sci_tsc'] = array(
		'#title' => 'TSC',
		'#type' => 'textfield',
		'#size' => '5',
		'#weight' => 67, 
		'#default_value' => isset($edit_data['sci_tsc'])?$edit_data['sci_tsc']:'0',
		'#required' => 0,
		'#maxlength' => 2
	);

	$form[$group]['sci_service'] = array(
		'#title' => 'Service',
		'#type' => 'textfield',
		'#size' => '5',
		'#weight' => 68, 
		'#default_value' => isset($edit_data['sci_service'])?$edit_data['sci_service']:'0',
		'#required' => 0,
		'#maxlength' => 3
	);


   $js ='
	    function checkUncheckAll(theElement){
	      var theForm = theElement.form, z = 0;
	      for(z=0; z<theForm.length;z++){
	        if(theForm[z].type == "checkbox" && theForm[z].name != "checkall"){
	          theForm[z].checked = theElement.checked;
	        }
	      }
	    }

		(function ($) {
			
			$(document).ready(function(){

				autocomplete_country("#edit-s-country");
				autocomplete_state("#edit-s-state", "#edit-s-country");
				autocomplete_city("#edit-s-city", "#edit-s-country", "#edit-s-state");

		  	$("#edit-s-zip").focusout(function(){
		  		do_pincode($(this).val(), "#edit-s-country", "#edit-s-state", "#edit-s-city" );
	  		});

        $("#edit-r-teacher").select2();

			});
		})(jQuery);
	';

	$css ='
		.form-item-s-phone-mobile {
			clear: both;
		}
		.form-item.form-item-r-course-center.form-type-textfield.form-group, .form-item-r-special {
    clear: left;
		}
		#dh-referral-form .ref-listed-hint {
			display: block;
			margin: 0 0 6px;
			font-weight: 600;
		}
	';

	drupal_add_js($js, 'inline');
	drupal_add_css($css, 'inline');

	if (arg(2) == 'add')
		$action = 'Add Referral';
	else
		$action = 'Update';

	$form['sub'] = array('#type' => 'submit', '#value' => $action, '#weight' => 50);
	$form['ref_aid'] = array('#type' => 'value', '#value' => isset($edit_data['ref_aid']) ? (int) $edit_data['ref_aid'] : 0);
  
  return $form;
}

function dh_referral_form_validate($form, &$form_state)
{
  $date_after_2_years = new DateTime(date('Y-m-d', strtotime('+2 year')));
  $end_date = new DateTime($form_state['input']['r_end']['date']);

  if($end_date > $date_after_2_years)
    form_set_error('r_end', t('Referral end date can not be greater then 2 years from now'));

  // At least one "listed for" course type. A referral with none never shows on any
  // application: the referral flag in the search list appears only for a ticked type.
  $listed = FALSE;
  foreach (array('r_listed_10d', 'r_listed_stp', 'r_listed_spl', 'r_listed_20d', 'r_listed_30d', 'r_listed_45d',
      'r_listed_60d', 'r_listed_tsc', 'r_listed_10d_seva', 'r_listed_lc_seva', 'r_listed_longseva') as $k)
    if (!empty($form_state['values'][$k]))
      $listed = TRUE;
  if (!$listed)
    form_set_error('r_listed_10d', t('Referral Information: tick at least one course type (10-Day, STP, 10D-SPL, ...).'));

  // ID numbers: the real number or nothing. A placeholder ("NO", "-", "NIL",
  // "ADHAR CARD") or a masked number would match every applicant who typed the
  // same thing (see dh_id_usable in application.inc).
  foreach (array('s_pancard' => 'Pancard', 's_aadhar' => 'Aadhar', 's_voter_id' => 'National ID', 's_passport' => 'Passport') as $k => $label)
  {
    $v = isset($form_state['input'][$k]) ? trim($form_state['input'][$k]) : '';
    if ($v <> '' && !dh_id_usable($v))
      form_set_error($k, t('@label: enter the real number, or leave it empty if the person does not have one.', array('@label' => $label)));
  }
}

// Save the referral form. Person details go into the referral's own r_* columns, never into dh_student. Every
// changed field is logged; the link to the person's real student record is set on add and kept on edit unless the
// details now match a different student; applications are re-flagged. Returns the referral id.
// $ref_id 0 = add. $route = 'referral' | 'center-referral' | 'at-portal'; $centre = the centre in the address.
function dh_referral_save(array $input, array $values, $ref_id, $route, $centre)
{
	global $user;
	$app = $app_r = $app_s = array();
	foreach ($input as $key => $value)
	{
		if (substr($key, 0, 2) == 's_')
			$app[$key] = $value;
		if (substr($key, 0, 2) == 'r_')
			$app_r[$key] = $value;
		if (substr($key, 0, 4) == 'sci_')
			$app_s[$key] = $value;
	}
	// Only these posted referral keys are taken; every other r_* key (r_readonly, r_deleted, r_student, r_id, ...) is dropped.
	$app_r = array_intersect_key($app_r, array_flip(array('r_listed_10d', 'r_listed_stp', 'r_listed_spl', 'r_listed_20d', 'r_listed_30d',
		'r_listed_45d', 'r_listed_60d', 'r_listed_tsc', 'r_listed_10d_seva', 'r_listed_lc_seva', 'r_listed_longseva', 'r_special',
		'r_start', 'r_end', 'r_reason', 'r_listed_by', 'r_teacher', 'r_course_center', 'r_course_type', 'r_course_start')));
	$app['s_dob'] = (isset($app['s_dob']['date']) && $app['s_dob']['date'] !== '') ? $app['s_dob']['date'] : NULL;

	// AT Portal form of a teacher: the referring teacher is always the logged-in teacher, not a posted value.
	// (A login without an Active teacher record keeps choosing from the list.)
	if ($route == 'at-portal' && ($at_id = _dh_referral_at_teacher_id()))
		$app_r['r_teacher'] = $at_id;
	foreach (array('r_teacher', 'r_course_type', 'r_course_center') as $k)
		if (!isset($app_r[$k]) || $app_r[$k] === '')
			$app_r[$k] = NULL;
	// Dates arrive as array('date' => 'Y-m-d'): store the string, or NULL when empty.
	foreach ($app_r as $k => $v)
		if (is_array($v))
			$app_r[$k] = (isset($v['date']) && $v['date'] !== '') ? $v['date'] : NULL;
	foreach (array('r_listed_10d', 'r_listed_stp', 'r_listed_spl', 'r_listed_20d', 'r_listed_30d', 'r_listed_45d', 'r_listed_60d', 'r_listed_tsc',
			'r_listed_10d_seva', 'r_listed_lc_seva', 'r_listed_longseva') as $k)
		if (!isset($app_r[$k]) || $app_r[$k] == '')
			$app_r[$k] = '0';
	$app_r['r_center'] = ($route == 'center-referral') ? (int) $centre : 0;

	if (isset($app['s_city']) && $app['s_city'] <> '')
	{
		$city_id = db_query('select c_id from dh_city where c_country = :co and c_state = :st and c_name = :n limit 1',
			array(':co' => $app['s_country'], ':st' => $app['s_state'], ':n' => $app['s_city']))->fetchField();
		if ($city_id <> '')
			$app['s_city'] = $city_id;
		else
		{
			$city = db_query('select ci.c_id from dh_pin_code p left join dh_city ci on p.pc_city = ci.c_id where pc_pin = :pin limit 0,1',
				array(':pin' => $app['s_zip']))->fetchField();
			if ($city > 0)
				$app['s_city'] = $city;
			else    // We just could not find the city, so lets just add it
				$app['s_city'] = db_insert('dh_city')->fields(array('c_country' => $app['s_country'], 'c_state' => $app['s_state'], 'c_name' => $app['s_city']))->execute();
		}
	}
	else
		unset($app['s_city']);                                  // blank: an edit keeps the stored city
	if (isset($app['s_f_name']))
		$app['s_f_name'] = dh_name_case($app['s_f_name']);
	if (isset($app['s_l_name']))
		$app['s_l_name'] = dh_name_case($app['s_l_name']);

	// The form's s_* / sci_* fields -> the referral's own columns.
	foreach (dh_referral_person_map() as $f => $c)
		if (strpos($f, 'sci_') === 0)
			$app_r[$c] = (isset($app_s[$f]) && ctype_digit((string) $app_s[$f])) ? (int) $app_s[$f] : 0;
		elseif (array_key_exists($f, $app))
			$app_r[$c] = $app[$f];
	$now = date('Y-m-d H:i:s');
	$app_r['r_updated_by'] = $user->uid;
	$app_r['r_updated'] = $now;
	$aid = !empty($values['ref_aid']) ? (int) $values['ref_aid'] : 0;

	if ($ref_id)
	{
		$old = db_query('select * from dh_referral where r_id = :r', array(':r' => $ref_id))->fetchAssoc();
		db_update('dh_referral')->fields($app_r)->condition('r_id', $ref_id)->execute();
		dh_referral_log_changes($ref_id, $old, $app_r);
		// Keep the current link while it still matches the typed details; switch only when it no longer does.
		$now_row = array_merge($old, $app_r);
		$m = dh_referral_match_sql(dh_referral_who($now_row, 'r_'), 's.s_');
		$still = FALSE;
		if ($m && (int) $old['r_student'] > 0)
			$still = db_query('select 1 from dh_student s where s.s_id = :cur and ' . $m[0], $m[1] + array(':cur' => (int) $old['r_student']))->fetchField();
		if (!$still)
		{
			$link = dh_referral_link_find(dh_referral_who_row($app_r));
			if ($link && $link != (int) $old['r_student'])
				dh_referral_set_link($ref_id, $link, 'typed match');
		}
	}
	else
	{
		$app_r['r_created_by'] = $user->uid;
		$app_r['r_created'] = $now;
		$app_r['r_moved'] = $now;
		$app_r['r_student'] = 0;
		$a = $aid ? db_query('select * from dh_applicant where a_id = :a', array(':a' => $aid))->fetchAssoc() : FALSE;
		if ($a && $a['a_photo'] !== '')
			$app_r['r_photo'] = $a['a_photo'];
		$ref_id = (int) db_insert('dh_referral')->fields($app_r)->execute();
		add_referral_activity($ref_id, 'Created', 'Referral created');
		$link = dh_referral_link_find($a ? $a : dh_referral_who_row($app_r));
		if ($link)
			dh_referral_set_link($ref_id, $link, $a ? "application $aid" : 'typed match');
	}
	update_referral_flag($ref_id);
	return $ref_id;
}

function dh_referral_form_submit($form, &$form_state)
{
	$ref_id = dh_referral_save($form_state['input'], $form_state['values'], arg(2) == 'edit' ? (int) arg(3) : 0, arg(0), arg(1));

	drupal_set_message(t("Details updated successfully"), 'status');

	if (arg(0) == 'center-referral')
	{
		// An end date that has passed puts the referral under Inactive: open that tab.
		$passed = $ref_id && db_query("select r_end < curdate() from dh_referral where r_id = :r", array(':r' => $ref_id))->fetchField();
		if ($passed)
			drupal_set_message(t('The End Date has passed, so this referral is under the Inactive tab. Set a later End Date to make it active.'), 'warning');
		drupal_goto ('center-referral/'.arg(1), $passed ? array('query' => array('show' => 'inactive')) : array());
	}
	elseif (arg(0) == 'at-portal')
		drupal_goto (!empty($form_state['values']['at_return']) ? $form_state['values']['at_return'] : 'at-portal');
	else
		drupal_goto ('referral/'.arg(1));
}

/**
 * The dh_teacher id of the logged-in user when the login is an Active teacher
 * (user name = t_code.t_gender), else FALSE.
 */
function _dh_referral_at_teacher_id()
{
  global $user;
  return db_query("select t_id from dh_teacher where t_status='Active' and CONCAT(t_code,'.',t_gender) = :name", array(':name' => $user->name))->fetchField();
}


function update_referral_flag($ref_id)
{
  // Re-flag applications for this referral: clear its old flags, then flag the applications in courses that have
  // not started yet which match, under the shared rule (dh_referral_match_sql in application.inc), the referral's
  // typed details (r_*) or its linked student's current details, within the referral's centre if it has one.
  $ref = db_query("select r.r_center, r.r_deleted, r.r_f_name, r.r_l_name, r.r_email, r.r_phone_mobile, r.r_pancard, r.r_aadhar, r.r_voter_id, r.r_passport,
      s.s_f_name, s.s_l_name, s.s_email, s.s_phone_mobile, s.s_pancard, s.s_aadhar, s.s_voter_id, s.s_passport
      from dh_referral r left join dh_student s on s.s_id = r.r_student where r.r_id = :r", array(':r' => $ref_id))->fetchAssoc();
  if (!$ref)
    return;

  $centre_clear = $ref['r_center'] ? " and a_center = ".(int) $ref['r_center'] : "";
  db_query("update dh_applicant set a_referral = 0 where a_referral = :r".$centre_clear, array(':r' => $ref_id));

  if ($ref['r_deleted'])
    return;

  $conds = $args = array();
  foreach (array('r_' => 'rt', 's_' => 'rs') as $prefix => $p)
  {
    $m = dh_referral_match_sql(dh_referral_who($ref, $prefix), 'a.a_', $p);
    if ($m)
    {
      $conds[] = $m[0];
      $args += $m[1];
    }
  }
  if (!$conds)
    return;
  $args[':ref'] = $ref_id;
  $centre = $ref['r_center'] ? " and a.a_center = ".(int) $ref['r_center'] : "";
  db_query("update dh_applicant a join dh_course co on a.a_course = co.c_id
      set a.a_referral = :ref
      where co.c_start > curdate() $centre and (".implode(' or ', $conds).")", $args);
}

function dh_addedit_referral()
{

	if ( arg(2) == 'add')
	{
		$new_row = array();
		if (isset($_REQUEST['aid']) && ($_REQUEST['aid'] <> '') )
		{
			// Fill in the form from an application. The id must be a number, and on the
			// AT Portal form the student must be one the teacher may see in their own
			// courses (the same rule as My Courses: course, side, from Day 1 attended/left).
			$aid = (string) $_REQUEST['aid'];
			$allowed = ctype_digit($aid);
			if ($allowed && arg(0) == 'at-portal')
				$allowed = function_exists('_at_view_applicant_in_my_courses') && _at_view_applicant_in_my_courses($aid);
			$row = $allowed ? db_query("select a.*, c.c_name as r_course_center, co.c_start as r_course_start, td_id as r_course_type,
					ac.ac_teen as sci_teen, ac.ac_10d as sci_10d, ac.ac_stp as sci_stp, ac.ac_spl as sci_spl, ac.ac_20d as sci_20d,
					ac.ac_30d as sci_30d, ac.ac_45d as sci_45d, ac.ac_60d as sci_60d, ac.ac_tsc as sci_tsc, ac.ac_service as sci_service
				from dh_applicant a left join dh_center c on a.a_center=c.c_id left join dh_course co on a.a_course=co.c_id left join dh_type_detail td on co.c_course_type=td.td_id
				left join dh_applicant_course ac on ac.ac_applicant = a.a_id
				where a_id = :aid limit 1", array(':aid' => $aid))->fetchAssoc() : FALSE;
			if ($row)
			{
				foreach( $row as $k => $v)
					$new_row[ str_replace("a_", "s_", $k) ] = $v;
				// Course Information: the application's course counts, each only when it fits its box
				// (some applications hold impossible numbers such as 32767); else the box stays 0.
				$count_box = array('sci_teen' => 3, 'sci_10d' => 3, 'sci_stp' => 2, 'sci_spl' => 2, 'sci_20d' => 2,
					'sci_30d' => 2, 'sci_45d' => 2, 'sci_60d' => 2, 'sci_tsc' => 2, 'sci_service' => 3);
				foreach ($count_box as $k => $len)
					if (!ctype_digit((string) $new_row[$k]) || strlen((string) $new_row[$k]) > $len)
						unset($new_row[$k]);
				$new_row['ref_aid'] = (int) $aid;                     // the save takes the photo and the link from this application
				$new_row['r_student'] = dh_referral_link_find($row);  // shows "Student record found" on the form
			}
			elseif (arg(0) == 'at-portal')
				drupal_set_message(t('Details can be filled in only for a student of your own courses. You can type the details below.'), 'warning');
			else
				drupal_set_message(t('The student details could not be filled in. You can type the details below.'), 'warning');
		}

		return drupal_get_form('dh_referral_form', $new_row);
	}		
	elseif (arg(2) == 'edit') {
		$ref = db_query('select * from dh_referral where r_id = :r', array(':r' => (int) arg(3)))->fetchAssoc();
		// Before the move script has run, the r_* columns are still empty: never open such a referral for editing.
		if ($ref && $ref['r_moved'] === NULL)
			return t('This referral is being updated by the system. Please try again in a few minutes.');
		$row = $ref ? dh_referral_form_row($ref) : array();
	}
		
	$form = drupal_get_form('dh_referral_form', $row);
	if (arg(2) == 'edit' && !empty($row['r_id']))
		return array('form' => $form, 'history' => array('#markup' => '<div class="ref-history" style="margin-top:24px">' . dh_referral_history_html($row['r_id']) . '</div>'));
	return $form;
}


function dh_referral_results()
{
	global $user;
  	$_SESSION['lasturi'] = $_SERVER['REQUEST_URI'];


	if(arg(0) == 'center-referral')
		$center_id = arg(1);
	else
		$center_id = 0;
	
	if (user_access ('access at profile') && !arg(1))
	   $out = '<h2>'.l("Back to AT-Portal", "/at-portal")."&nbsp;&nbsp;";
    else
        $out = '<h2>'.l("Back to Dashboard", "centre/".arg(1))."&nbsp;&nbsp;";

 	if (user_access ('manage referral list') && $center_id == 0)
 		$out .= "|&nbsp;&nbsp;".l("Add Referral", "referral/".arg(1).'/add');

 	if (user_access ('manage center referral list') && $center_id <> 0)
 		$out .= "|&nbsp;&nbsp;".l("Add Center Referral", "center-referral/".arg(1).'/add');

 	$out .= '</h2>';

	// Optional deep-link: /referral/{c}?ref=N (or /center-referral/{c}?ref=N) shows
	// just that one referral - used by the "Referral-List" flag in search results.
	$ref_filter = (isset($_REQUEST['ref']) && ctype_digit((string) $_REQUEST['ref'])) ? (int) $_REQUEST['ref'] : 0;
	$ref_clause = $ref_filter ? " and r_id=$ref_filter" : "";

	// A centre's list has three tabs: Active, Inactive (end date passed) and Deleted.
	// The global referral list has no tabs and is unchanged.
	$tab = '';
	if ($center_id)
	{
		$tab = (isset($_GET['show']) && in_array($_GET['show'], array('inactive', 'deleted'), TRUE)) ? $_GET['show'] : 'active';
		if ($ref_filter)
		{
			$state = db_query("select r_deleted, r_end >= curdate() as ok from dh_referral where r_id = :r and r_center = :c",
				array(':r' => $ref_filter, ':c' => $center_id))->fetchAssoc();
			if ($state)
				$tab = dh_referral_tab_of($state['r_deleted'], $state['ok']);
		}
		$out .= dh_centre_referral_tab_bar($center_id, $tab);
	}


	$iPod    = stripos($_SERVER['HTTP_USER_AGENT'],"iPod");
	$iPhone  = stripos($_SERVER['HTTP_USER_AGENT'],"iPhone");
	$iPad    = stripos($_SERVER['HTTP_USER_AGENT'],"iPad");
	drupal_add_css( libraries_get_path("editor"). "/DataTables/datatables.min.css");
	drupal_add_js( libraries_get_path("editor").  "/DataTables/datatables.min.js");
	if ( !($iPad || $iPhone || $iPod) )
	{
		drupal_add_js( libraries_get_path("editor").  "/DataTables/Buttons-1.5.1/js/buttons.html5.min.js");
		drupal_add_js( libraries_get_path("editor").  "/DataTables/Buttons-1.5.1/js/buttons.print.min.js");
	}

	drupal_add_css( drupal_get_path('module', 'dh_manageapp'). "/css/jquery-confirm.min.css");
	drupal_add_css( drupal_get_path('module', 'dh_manageapp'). "/css/jquery-confirm-responsive.css");
	drupal_add_js( drupal_get_path('module', 'dh_manageapp'). "/js/jquery-confirm.min.js");
	
	drupal_add_css(drupal_get_path('module', 'dh_manageapp').'/css/tables.css' );

	$tab_where = dh_referral_tab_where($center_id, $tab);

	$q = dh_referral_list_sql("{$tab_where} and r_center={$center_id} {$ref_clause}");

	//c.c_name as 'last_course'
	//drupal_set_message($q);
//and s_status='Confirmed' 
	if ($user->uid == 1)
	{
		drupal_set_message($q);
	}
	$deleted_log = array();
	if ($tab == 'deleted')
	{
		$res_log = db_query("select l.rl_referral, l.rl_tstamp, u.name from dh_referral_log l left join users u on u.uid = l.rl_user
			where l.rl_event = 'Deleted' and l.rl_referral in (select r_id from dh_referral where r_center = :c and r_deleted = 1)
			order by l.rl_id", array(':c' => $center_id));
		foreach ($res_log as $l)
			$deleted_log[$l->rl_referral] = array('when' => $l->rl_tstamp, 'who' => $l->name);    // the last one wins
	}

	$can_history = $center_id ? user_access('manage center referral list') : user_access('manage referral list');
	$result = db_query($q);
	$rows = array();
	while( $r = $result->fetchAssoc() )
	{
		unset($rs);

		$rs['sid'] = $r['r_student'];
		$rs['ref_id'] = $r['r_id'];
		$rs['history'] = $can_history ? 1 : 0;


		if (user_access('manage referral list') && !$center_id)
		  $rs['name'] = _ma_make_link($r['Full Name'],'referral/'.arg(1).'/edit/'.$rs['ref_id']);
		elseif ($tab == 'deleted')
		  $rs['name'] = check_plain($r['Full Name']);      // a deleted referral is undeleted first, then edited
		elseif (user_access('manage center referral list') && $center_id)
		  $rs['name'] = _ma_make_link($r['Full Name'],'center-referral/'.arg(1).'/edit/'.$rs['ref_id']);
		else
		  $rs['name'] = check_plain((string) $r['Full Name']);

        if($r['r_special'])
            $rs['name'] = $rs['name']."<br>(Special List)";

    $readonly = "";
    if($r['r_readonly'])
      $readonly = " checked=checked ";


		if (user_access('delete referral list') && !$center_id)
			$rs['del'] = l("Delete", "referral/".arg(1)."/".$rs['ref_id']."/delete", array("attributes" => array("class" => array("ref-del")))).' <label for="'.$rs['ref_id'].'">r-only</label> <input type="checkbox" class="referral-readonly" id="'.$rs['ref_id'].'" value="'.$rs['ref_id'].'" '.$readonly.'>' ;
		elseif (user_access('delete center referral list') && $tab == 'deleted')
			$rs['del'] = l("Undelete", "center-referral/".arg(1)."/".$rs['ref_id']."/undelete",
				array("query" => array("token" => drupal_get_token('referral-undelete-'.$rs['ref_id'])), "attributes" => array("class" => array("ref-undel"))));
		elseif (user_access('delete center referral list') && $center_id)
			$rs['del'] = l("Delete", "center-referral/".arg(1)."/".$rs['ref_id']."/delete",
				array("query" => ($tab == 'inactive' ? array("show" => "inactive") : array()), "attributes" => array("class" => array("ref-del")))) ;
		else
			$rs['del'] = "No access";

		if ($tab == 'deleted')
		{
			// When and by whom: the last "Deleted" line of the activity log, else the last update.
			$d = isset($deleted_log[$r['r_id']]) ? $deleted_log[$r['r_id']] : array('when' => $r['r_updated'],
				'who' => db_query("select name from users where uid = :u", array(':u' => (int) $r['r_updated_by']))->fetchField());
			$rs['deleted_on'] = $d['when'] ? date('d M Y', strtotime($d['when'])) : '';
			$rs['deleted_by'] = check_plain((string) $d['who']);
			if (dh_referral_twins($r['r_id']))
				$rs['name'] .= '<br><span class="ref-twin">'.t('This person has another referral here').'</span>';
		}

    if($center_id)
    {
      $rs['ref_by_title'] = "Center Referral By:";
      $rs['ref_by'] = check_plain((string) $r['r_listed_by']);
    }
    else
    {
      $rs['ref_by_title'] = "Referring Teacher:";
      $rs['ref_by'] = "";
      if($r['teacher_id'])
        $rs['ref_by'] = '<a href="#" id="'.$r['teacher_id'].'" class="get-at-info" >'.$r['teacher'].'</a>';
    }

    $r['r_course_type'] = db_query("select td_val1 FROM dh_type_detail where td_id=:td_id", array(':td_id' => $r['r_course_type']))->fetchField();
    $rs['ref_course'] = "Center: " . check_plain((string) $r['r_course_center']) . ", Type: " . check_plain((string) $r['r_course_type']) . ", Start-Date: " . check_plain((string) $r['r_course_start']);

    $rs['gender'] = (strtoupper($r['s_gender'])=='M')?'Male':'Female';
		//if ($r['City'] == '')
		//	$r['City'] = $r['s_city_str'];
		$rs['location'] = check_plain($r['Country'].', '.$r['State'].', '.$r['City']);
		$rs['city'] = check_plain((string) $r['City']);
		$rs['state'] = check_plain((string) $r['State']);
		$rs['country'] = check_plain((string) $r['Country']);
		$rs['pin'] = check_plain((string) $r['s_zip']);
		$rs['age'] = $r['Age'];
		$rs['address'] = check_plain((string) $r['s_address']);//." - ".$r['s_zip'];			
		$rs['contact'] = '<label>H:&nbsp;</label>'.check_plain((string) $r['s_phone_home'])." <label>M:&nbsp;</label>".check_plain((string) $r['s_phone_mobile'])." <label>O:&nbsp;</label>".check_plain((string) $r['s_phone_office'])." <label>Email:&nbsp;</label>".check_plain((string) $r['s_email']);
		$rs['contact_home'] = check_plain((string) $r['s_phone_home']);
		$rs['contact_mobile'] = check_plain((string) $r['s_phone_mobile']);
		$rs['contact_office'] = check_plain((string) $r['s_phone_office']);
		$rs['contact_email'] = check_plain((string) $r['s_email']);
		$rs['aadhar'] = check_plain((string) $r['s_aadhar']);
		$rs['pancard'] = check_plain((string) $r['s_pancard']);
		$rs['passport'] = check_plain((string) $r['s_passport']);
		$rs['voter_id'] = check_plain((string) $r['s_voter_id']);

		$rs['course_teen'] = $r['sci_teen']?$r['sci_teen']:"0";
		$rs['course_10d'] = $r['sci_10d']?$r['sci_10d']:"0";
		$rs['course_stp'] = $r['sci_stp']?$r['sci_stp']:"0";
		$rs['course_spl'] = $r['sci_spl']?$r['sci_spl']:"0";
		$rs['course_20d'] = $r['sci_20d']?$r['sci_20d']:"0";
		$rs['course_30d'] = $r['sci_30d']?$r['sci_30d']:"0";
		$rs['course_45d'] = $r['sci_45d']?$r['sci_45d']:"0";
		$rs['course_60d'] = $r['sci_60d']?$r['sci_60d']:"0";
		$rs['course_tsc'] = $r['sci_tsc']?$r['sci_tsc']:"0";
		$rs['course_seva'] = $r['sci_service']?$r['sci_service']:"0";

		$rs['first_course'] = $rs['last_course'] = '';

		$rs['ref_10d'] = $r['r_listed_10d']?"Yes":"No";
		$rs['ref_stp'] = $r['r_listed_stp']?"Yes":"No";
		$rs['ref_spl'] = $r['r_listed_spl']?"Yes":"No";
		$rs['ref_20d'] = $r['r_listed_20d']?"Yes":"No";
		$rs['ref_30d'] = $r['r_listed_30d']?"Yes":"No";
		$rs['ref_45d'] = $r['r_listed_45d']?"Yes":"No";
		$rs['ref_60d'] = $r['r_listed_60d']?"Yes":"No";
		$rs['ref_tsc'] = $r['r_listed_tsc']?"Yes":"No";
		$rs['ref_10dseva'] = $r['r_listed_10d_seva']?"Yes":"No";
		$rs['ref_lcseva'] = $r['r_listed_lc_seva']?"Yes":"No";
		$rs['ref_longseva'] = $r['r_listed_longseva']?"Yes":"No";
		$rs['ref_reason'] = check_plain((string) $r['r_reason']);
		$rs['ref_start'] = $r['r_start'];
		$rs['ref_end'] = $r['r_end'];

		$rs['Education'] = check_plain((string) $r['s_education']);
		$rs['Company'] = check_plain((string) $r['s_company']);
		$rs['Dept'] = check_plain((string) $r['s_department']);
		$rs['Occ'] = check_plain((string) $r['s_occupation']);
		if ($r['s_occupation'] == '')
			$rs['Occ'] = check_plain((string) $r['s_occupation_past']);
		$rs['Designation'] = check_plain((string) $r['s_designation']);
		$rs['photo'] = check_url(dh_referral_photo_url($r));
		$rs['link_line'] = dh_referral_link_summary($r['r_student']);
		//$rows[] = array_values($rs);
		
		$rows[] = $rs;
	}
	//$header = array('Detail', 'Applicant Name', 'Course Name', 'Status', 'ConfNo' , 'Gender', 'Country/State/City', 'Age');
	$header = array();
	$attributes = array('id' => 'table-applicants');
	$out .= theme('table', array('header' => $header, 'rows' => array(), 'attributes' => $attributes));
	$data = json_encode($rows);


	$button_access = '';
	if (user_access('export data'))
		if ( !($iPad || $iPhone || $iPod) )
			$button_access = '                        
				$.extend( true, {}, buttonCommon, {
      			    extend: "excelHtml5",
	            	title: "Student Data"
				} )
			';

/*

	            $.extend( true, {}, buttonCommon, {
	                extend: "pdfHtml5",
	            	title: "A-List"
				} ),


 */
	//$out .= '<div id="replace-me"></div>';
	$js = '
		function format ( d ) {
			var pregnant = "", photo = "";
			if ( d.photo )
			{
				photo = "<td colspan=2><img width=\"150\" src=\""+d.photo+"\" /></td>";
			}
		    return "<div class=\"slider\">"+
		        "<table cellpadding=\"5\" cellspacing=\"0\" border=\"0\" style=\"padding-left:50px;\">"+	        
		            "<tr>"+
		                "<td><label>Address:</label></td>"+
		                "<td colspan=\"3\">"+d.address+", "+d.location+"</td>"+
		             "</tr>"+
		             "<tr>"+
		                "<td><label>Contact:</label></td>"+
		                "<td colspan=\"3\">"+d.contact+"</td>"+
		            "</tr>"+
		            "<tr>"+
		                "<td><label>Pancard:</label></td>"+
		                "<td colspan=\"3\">"+d.pancard+"</td>"+
		            "</tr>"+
		            "<tr>"+
		                "<td><label>Aadhar:</label></td>"+
		                "<td colspan=\"3\">"+d.aadhar+"</td>"+
		            "</tr>"+
		            "<tr>"+
		                "<td><label>National ID:</label></td>"+
		                "<td colspan=\"3\">"+d.voter_id+"</td>"+
		            "</tr>"+
		            "<tr>"+
		                "<td><label>Passport:</label></td>"+
		                "<td colspan=\"3\">"+d.passport+"</td>"+
		            "</tr>"+
		            "<tr>"+
		                "<td><label>Occupation/Edu:</label></td>"+
		                "<td>"+d.Occ+"/"+d.Education +"</td>"+
		                "<td><label>Company:</label></td>"+
		                "<td>"+d.Company+"</td>"+
		            "</tr>"+
		            "<tr>"+
			            "<td><label>Designation:</label></td>"+
		                "<td>"+d.Designation+"</td>"+
		                "<td><label>Department:</label></td>"+
		                "<td>"+d.Dept+"</td>"+photo+
		            "</tr>"+
		            (d.link_line ? "<tr><td colspan=\"4\"><b>"+d.link_line+"</b></td></tr>" : "")+
		            "<tr>"+
			            "<td><label>Referral listed for:</label></td>"+
		                "<td><table><tr><td>10d</td><td>STP</td><td>SPL</td><td>20d</td><td>30d</td><td>45d</td><td>60d</td><td>TSC</td><td>10-Day Seva</td><td>LC Seva</td><td>Long Term Seva</td></tr>"+
		                "<tr><td>"+d.ref_10d+"</td><td>"+d.ref_stp+"</td><td>"+d.ref_spl+"</td><td>"+d.ref_20d+"</td><td>"+d.ref_30d+"</td><td>"+d.ref_45d+"</td><td>"+d.ref_60d+"</td><td>"+d.ref_tsc+"</td><td>"+d.ref_10dseva+"</td><td>"+d.ref_lcseva+"</td><td>"+d.ref_longseva+"</td></tr></table></td>"+
		            "</tr>"+
		            "<tr>"+
		                "<td><label>Reason/Remarks:</label></td>"+
		                "<td>"+d.ref_reason+"</td>"+
		                "<td><label>"+d.ref_by_title+"</label></td>"+
		                "<td>"+d.ref_by+"</td>"+			            	
		            "</tr>"+
		            "<tr>"+
			            "<td><label>Course Information:</label></td>"+
		                "<td><table><tr><td>Teen</td><td>10d</td><td>STP</td><td>SPL</td><td>TSC</td><td>20d</td><td>30d</td><td>45d</td><td>60d</td><td>Seva</td></tr>"+
		                "<tr><td>"+d.course_teen+"</td><td>"+d.course_10d+"</td><td>"+d.course_stp+"</td><td>"+d.course_spl+"</td><td>"+d.course_tsc+"</td><td>"+d.course_20d+"</td><td>"+d.course_30d+"</td><td>"+d.course_45d+"</td><td>"+d.course_60d+"</td><td>"+d.course_seva+"</td></tr></table></td>"+
		            "</tr>"+
		            "<tr>"+
		            "<td><label>Referral-Course:</label></td>"+
                "<td colspan=3>"+d.ref_course+"</td>"+
                "</tr>"+
                (d.history ? "<tr><td colspan=4><div class=\"activity-log-"+d.ref_id+"\">Loading History...</div></td></tr>" : "")+
		        "</table>"+
		    "</div>";
		}

		(function ($) {
			$(document).ready(function(){

				var dataset = '.$data.';
				var comment = "";			

			    var buttonCommon = {
			        exportOptions: {
			            format: {
			            	header: function( data, column, node ) {
			            		var h = ["Name", "Gender", "Age", "Courses", "PhoneMobile", "PhoneHome", "PhoneOffice", "Email", "Education", "Occupation", "Company", "Designation/Dept", "Address", "Pin", "City", "State","Country", ""]; 
			            		return h[column];
			            	},
			                body: function ( data, row, column, node ) {
			                	var tmp = table.rows().data();
			                	var a;
			                	if ( column == 1 )
			                	{
			                		return tmp[ row ].gender; 
			                	}
			                	else if ( column == 2 )
			                	{
			                		return tmp[ row ].age; 
			                	}
			                	else if ( column == 3 )
			                	{
			                		a = "S: "+(+tmp[ row ].course_10d + +tmp[ row ].course_stp)+" L: "+(+tmp[ row ].course_20d + +tmp[ row ].course_30d + +tmp[ row ].course_45d + +tmp[ row ].course_60d + +tmp[ row ].course_spl + +tmp[ row ].course_tsc )+ " Seva: "+ tmp[ row ].course_seva; 
			                		return a; 
			                	}
			                	else if ( column == 4 )
			                	{
			                		return tmp[ row ].contact_mobile; 
			                	}
			                	else if ( column == 5 )
			                	{
			                		return tmp[ row ].contact_home; 
			                	}
			                	else if ( column == 6 )
			                	{
			                		return tmp[ row ].contact_office; 
			                	}
			                	else if ( column == 7 )
			                	{
			                		return tmp[ row ].contact_email; 
			                	}
			                	else if ( column == 8 )
			                	{
			                		return tmp[ row ].Education; 
			                	}
			                	else if ( column == 9 )
			                	{
			                		return tmp[ row ].Occ; 
			                	}
			                	else if ( column == 10 )
			                	{
			                		return tmp[ row ].Company; 
			                	}
			                	else if ( column == 11 )
			                	{
			                		return tmp[ row ].Designation + " / " + tmp[ row ].Dept; 
			                	}
			                	else if ( column == 12 )
			                	{
			                		return tmp[ row ].address; 
			                	}
			                	else if ( column == 13 )
			                	{
			                		return tmp[ row ].pin; 
			                	}
			                	else if ( column == 14 )
			                	{
			                		return tmp[ row ].city; 
			                	}
			                	else if ( column == 15 )
			                	{
			                		return tmp[ row ].state; 
			                	}
			                	else if (column == 16) {
			                		return tmp[ row ].country; 
			                	}
			                	return data;
			                }
			            }
			        }
			    };


			    var iOS = !!navigator.platform && /iPad|iPhone|iPod/.test(navigator.platform);

				var table = $("#table-applicants").DataTable({
					data: dataset,					
			        columns: [
			            {
			                "class":          "details-control",
			                "orderable":      false,
			                "data":           null,
			                "title":		  "Detail",
			                "defaultContent": ""
			            },				        
			            { data: "name", "title" : "Applicant Name" },
			            { data: "gender", "title" : "Gender" },
				        { data: "age", "title" : "Age"},
			   			{ data: "contact", "title" : "Email" },
				        { data: "ref_by", "title" : "Referred By" },
				        { data: "ref_start", "title" : "Start Date" },
				        { data: "ref_end", "title" : "End Date" },'.($tab == 'deleted' ? '
				        { data: "deleted_on", "title" : "Deleted On" },
				        { data: "deleted_by", "title" : "Deleted By" },
				        { data: "del", "title" : "Undelete" },' : '
				        { data: "del", "title" : "Delete" },').'
		            ],
				});

			    // Add event listener for opening and closing details
			    $("#table-applicants tbody").on("click", "td.details-control", function () {
			        var tr = $(this).closest("tr");
			        var row = table.row( tr );
			 
			        if ( row.child.isShown() ) {
			            // This row is already open - close it
			            $("div.slider", row.child()).slideUp( function () {
			                row.child.hide();
			                tr.removeClass("shown");
			            });
			        }
			        else {
			            // Open this row
			            row.child( format(row.data()), "no-padding" ).show();
			            tr.addClass("shown");
			 
			            $("div.slider", row.child()).slideDown();
                  if (row.data().history) $(".activity-log-"+row.data().ref_id).load("/referral/get-activity/"+row.data().ref_id);
			        }
			    });

	                
				$("#table-applicants tbody").on("click", ".ref-del", function() {
					return confirm("Are you sure you want to delete record?");
				});

				$("#table-applicants tbody").on("click", ".ref-undel", function() {
					return confirm("Undelete this referral? It goes back under Active, or under Inactive if its end date has passed.");
				});

        $("#table-applicants tbody").on("change", ".referral-readonly", function() {
          ref_id = $(this).attr("id");
          check_box = $(this);

          if($(this).is(":checked")) {

           $.confirm({
              title: "Add Readonly Flag to Referral.",
              buttons: {
                  Ok: {
                      text: "Ok",
                      btnClass: "btn-blue",
                      action: function () {
                          $.getJSON( "/referral/read-only/"+ref_id, { readonly: "1" } )
                    .done(function( json ) {
                      if (json.status == "OK")
                      {
                        alert(json.msg)
                      }
                      else
                        alert("Update failed!\n"+json.msg)
                    })
                    .fail(function( jqxhr, textStatus, error ) {
                      var err = textStatus + ", " + error;
                      alert("Error updating "+err);
                  });


                      }
                  },
                  Cancel: function () {
                      check_box.attr("checked", false);
                  },
              },
              onContentReady: function () {
                  // bind to events
                  var jc = this;
                  this.$content.find("form").on("submit", function (e) {
                      // if the user submits the form by pressing enter in the field.
                      e.preventDefault();
                      jc.$$formSubmit.trigger("click"); // reference the button and click it
                  });
              }
          });


          }
          else {

           $.confirm({
              title: "Remove Readonly Flag from Referral.",
              buttons: {
                  Ok: {
                      text: "Ok",
                      btnClass: "btn-blue",
                      action: function () {
                          $.getJSON( "/referral/read-only/"+ref_id, { readonly: "0" } )
                    .done(function( json ) {
                      if (json.status == "OK")
                      {
                        alert(json.msg)
                      }
                      else
                        alert("Update failed!\n"+json.msg)
                    })
                    .fail(function( jqxhr, textStatus, error ) {
                      var err = textStatus + ", " + error;
                      alert("Error updating "+err);
                  });


                      }
                  },
                  Cancel: function () {
                      check_box.attr("checked", true);
                  },
              },
              onContentReady: function () {
                  // bind to events
                  var jc = this;
                  this.$content.find("form").on("submit", function (e) {
                      // if the user submits the form by pressing enter in the field.
                      e.preventDefault();
                      jc.$$formSubmit.trigger("click"); // reference the button and click it
                  });
              }
          });


          }





        });

        $("body").on("click", ".get-at-info", function() {
          teacher_id = $(this).attr("id");
          $.getJSON( "/at-schedule/get-at-info/"+teacher_id )
            .done(function( json ) {
              if (json.status == "OK")
              {
                $.alert(
                  "<b><u>"+json.at_name+" ( "+json.at_year+" )</b></u><br><br>"+
                  "<b>Status:</b> "+json.at_status+"<br>"+
                  "<b>Mobile:</b> "+json.at_phone+"<br>"+
                  "<b>Email:</b> "+json.at_email+"<br>"+
                  "<b>Location:</b> "+json.at_location+"<br>"
                );
              }
              else
                $.alert("Not able to get AT Info")
            })
            .fail(function( jqxhr, textStatus, error ) {
            var err = textStatus + ", " + error;
            $.alert("Not able to get AT Info "+err);
            });
          return false;
        });

			});
		})(jQuery);

	';
	drupal_add_js($js, 'inline');	
	return $out;

}


function referral_delete( $id )
{
	global $user;

	$fields['r_updated_by'] = $user->uid;
	$fields['r_updated'] = date('Y-m-d H:i:s');
	$fields['r_deleted'] = 1;

  $readonly = db_query("select r_readonly from dh_referral where r_id=:r_id", array(":r_id"=>$id))->fetchField();

  if($readonly)
  {
    drupal_set_message("Deletion failed, referral is flagged readonly.", 'error');
  }
  else
  {
    db_update('dh_referral')->fields($fields)->condition('r_id', $id )->execute();
    db_query("update dh_applicant set a_referral=0 where a_referral=$id");
    add_referral_activity($id, "Deleted", "Referral Deleted");
    drupal_set_message("Referral deleted successfully.");
    if (arg(0) == 'center-referral')
      drupal_set_message(t('It is now under the Deleted tab, where it can be undeleted.'));
  }



	if (arg(0) == 'center-referral')
		// back to the tab the Delete was clicked on
		drupal_goto ('center-referral/'.arg(1), (isset($_GET['show']) && $_GET['show'] === 'inactive') ? array('query' => array('show' => 'inactive')) : array());
	else
		drupal_goto ('referral/'.arg(1));
}


function referral_readonly($id)
{
  $out = array('status' => 'OK', 'msg' => '');
  $want = isset($_REQUEST['readonly']) ? (string) $_REQUEST['readonly'] : '';
  if ($id > 0 && ($want === '1' || $want === '0'))
    $out['msg'] = dh_referral_set_readonly($id, $want === '1');
  else
  {
    $out['status'] = 'Failed';
    $out['msg'] = 'Invalid Params.';
  }
  drupal_json_output($out);
  exit;
}


function get_referral_activity($ref_id)
{
  // The menu's access callback (dh_referral_can_edit) has already checked this user may edit the referral.
  print dh_referral_history_html($ref_id);
  exit;
}

function add_referral_activity($ref_id, $ref_event, $ref_msg)
{
  global $user;

  $uid = $user->uid;
  if(!$uid)
  {
    $system_uids = db_query("select td_key, td_val1 from dh_type_detail where td_type = 'COURSE-APPLICANT'")->fetchAllKeyed();
    $uid = $system_uids['COURSE-SYSTEM-UID'];
  }

  $f['rl_referral'] = $ref_id;
  $f['rl_event'] = $ref_event;
  $f['rl_msg'] = $ref_msg;
  $f['rl_user'] = $uid;
  db_insert('dh_referral_log')->fields($f)->execute();
}


/* ---- Centre referral list: Active / Inactive / Deleted tabs, and Undelete ---- */

// The tabs of a centre's referral list. Active = not deleted, end date today or later
// (the search list shows a referral until its end date); Inactive = not deleted, end
// date passed; Deleted = deleted, whatever its end date.
function dh_centre_referral_tabs()
{
	return array('active' => t('Active'), 'inactive' => t('Inactive (end date passed)'), 'deleted' => t('Deleted'));
}

// Which tab a referral belongs on, from r_deleted and (r_end >= today).
function dh_referral_tab_of($deleted, $end_ok)
{
	if ($deleted)
		return 'deleted';
	return $end_ok ? 'active' : 'inactive';
}

// Is a referral still valid on its End Date? Valid through the whole end date: end date today or
// later (no end date counts as valid). The same rule as the Active tab (r_end >= curdate()), so the
// search page, the AT Portal and the Dipi App show a referral exactly while the list calls it Active.
// "Today" is the database date, not PHP's: PHP follows each user's own time zone.
function dh_referral_end_ok($r_end)
{
	$today = &drupal_static(__FUNCTION__);
	if (!isset($today))
		$today = db_query("select curdate()")->fetchField();
	return (string) $r_end === '' || (string) $r_end >= $today;
}

// The condition for one tab: Active = not deleted, end date today or later; Inactive = not deleted, end date passed;
// Deleted = deleted. Any other value counts as Active.
function dh_referral_tab_cond($tab)
{
	if ($tab == 'deleted')
		return "(r_deleted = 1)";
	if ($tab == 'inactive')
		return "(r_deleted = 0) and (r_end < curdate())";
	return "(r_deleted = 0) and (r_end >= curdate())";
}

// The list query's condition. A centre list has three tabs; the main (global) list shows active referrals only
// (ATs see their expired and deleted ones in the AT Portal).
function dh_referral_tab_where($center_id, $tab)
{
	return dh_referral_tab_cond($center_id ? $tab : 'active');
}

// How many each tab shows: one per referral, as the list shows.
function dh_centre_referral_counts($centre)
{
	$n = array();
	foreach (array_keys(dh_centre_referral_tabs()) as $tab)
		$n[$tab] = (int) db_query("select count(*) from dh_referral r where ".dh_referral_tab_where($centre, $tab)." and r.r_center = :c", array(':c' => $centre))->fetchField();
	return $n;
}

// The tab links above a centre's list, with a line saying what the open tab holds.
function dh_centre_referral_tab_bar($centre, $tab)
{
	$n = dh_centre_referral_counts($centre);
	$out = '<ul class="nav nav-tabs ref-tabs" style="margin:6px 0 10px">';
	foreach (dh_centre_referral_tabs() as $k => $label)
		$out .= '<li'.($k == $tab ? ' class="active"' : '').'>'.l($label.' ('.$n[$k].')', 'center-referral/'.$centre,
			$k == 'active' ? array() : array('query' => array('show' => $k))).'</li>';
	$out .= '</ul>';
	$help = array(
		'active' => t('Referrals whose End Date is today or later. Applicants are shown as referred while the end date has not passed.'),
		'inactive' => t('Referrals whose End Date has passed. To make one active again, open it and set a later End Date.'),
		'deleted' => t('Deleted referrals. Undelete puts one back under Active, or under Inactive if its end date has passed.'),
	);
	return $out.'<p class="ref-tab-help">'.$help[$tab].'</p>';
}

// Other referrals of the same centre that are not deleted and are for the same person: the shared matching rule
// on the typed details (any real ID, or first + last name with the email or mobile), or the same linked student.
// Returns rows of r_id, name, r_end, active (1 = end date today or later).
function dh_referral_twins($ref_id)
{
	$ref = db_query('select r_center, r_student, r_f_name, r_l_name, r_email, r_phone_mobile, r_pancard, r_aadhar, r_voter_id, r_passport
		from dh_referral where r_id = :r', array(':r' => $ref_id))->fetchAssoc();
	if (!$ref || !$ref['r_center'])
		return array();
	$m = dh_referral_match_sql(dh_referral_who($ref, 'r_'), 'r.r_');
	$cond = $m ? $m[0] : '';
	$args = $m ? $m[1] : array();
	if ($ref['r_student'])
	{
		$cond = $cond ? "($cond or r.r_student = :link)" : 'r.r_student = :link';
		$args[':link'] = (int) $ref['r_student'];
	}
	if ($cond === '')
		return array();
	$args[':me'] = $ref_id;
	$args[':c'] = $ref['r_center'];
	return db_query("select r.r_id, concat(r.r_f_name, ' ', r.r_l_name) as name, r.r_end, (r.r_end >= curdate()) as active
		from dh_referral r where r.r_center = :c and r.r_deleted = 0 and r.r_id <> :me and $cond order by r.r_id", $args)->fetchAll();
}

// Undelete a deleted centre referral. It goes back under Active or Inactive by its end
// date, the activity log says so, and applications in courses that have not started are
// matched to it again (as on any save). Returns array('tab', 'end', 'twins') or FALSE
// when it is not a deleted centre referral.
// $global = a main-list (AT) referral from the AT Portal: the expiry cron starts again (new email, then 100 days; decision 10).
function dh_referral_undelete($ref_id, $global = FALSE)
{
	global $user;
	$r = db_query('select r_center, r_end, r_end >= curdate() as ok from dh_referral where r_id = :r and r_deleted = 1 and ' . ($global ? 'r_center = 0' : 'r_center <> 0'),
		array(':r' => $ref_id))->fetchAssoc();
	if (!$r)
		return FALSE;
	$fields = array('r_deleted' => 0, 'r_updated' => date('Y-m-d H:i:s'), 'r_updated_by' => $user->uid);
	if ($global)
		$fields['r_email_notification_date'] = NULL;
	$n = db_update('dh_referral')->fields($fields)->condition('r_id', $ref_id)->condition('r_deleted', 1)->execute();
	if (!$n)
		return FALSE;
	$tab = dh_referral_tab_of(0, $r['ok']);
	add_referral_activity($ref_id, 'Undeleted', $tab == 'active'
		? 'Referral undeleted: Active (end date '.$r['r_end'].')'
		: 'Referral undeleted: Inactive (end date '.$r['r_end'].' has passed)');
	update_referral_flag($ref_id);
	return array('tab' => $tab, 'end' => $r['r_end'], 'twins' => dh_referral_twins($ref_id));
}

// center-referral/{centre}/{id}/undelete (the Undelete button on the Deleted tab).
function referral_undelete_page($centre, $ref_id)
{
	$back = 'center-referral/'.$centre;
	if (!isset($_GET['token']) || !drupal_valid_token($_GET['token'], 'referral-undelete-'.$ref_id))
	{
		drupal_set_message(t('The Undelete link has expired. Please click Undelete again.'), 'error');
		drupal_goto($back, array('query' => array('show' => 'deleted')));
	}
	$res = dh_referral_undelete($ref_id);
	if (!$res)
	{
		drupal_set_message(t('This referral could not be undeleted. It may have been undeleted already.'), 'error');
		drupal_goto($back, array('query' => array('show' => 'deleted')));
	}
	if ($res['tab'] == 'active')
		drupal_set_message(t('Referral undeleted. It is now under the Active tab.'));
	else
		drupal_set_message(t('Referral undeleted. It is under the Inactive tab because its End Date (@d) has passed. To make it active, open it and set a later End Date.',
			array('@d' => date('d M Y', strtotime($res['end'])))));
	if ($res['twins'])
	{
		$links = array();
		foreach ($res['twins'] as $t)
			$links[] = l($t->name, $back.'/edit/'.$t->r_id).' ('.($t->active ? t('Active') : t('Inactive')).', '.t('ends @d', array('@d' => date('d M Y', strtotime($t->r_end)))).')';
		drupal_set_message(t('Note: this person already had another referral at this centre: !list. There are now two.', array('!list' => implode(', ', $links))), 'warning');
	}
	drupal_goto($back, $res['tab'] == 'inactive' ? array('query' => array('show' => 'inactive')) : array());
}

// ---- Referral photos -------------------------------------------------------------------------------------------------
// The lists show a referral's photo through referral-photo/<referral id>. The photo is the linked student's, else the
// referral's own (the same rule as dh_referral_list_sql). Finalized student photos live in S3 (student-sync), photos
// taken from an application too (show-photo), so a /system/files link to them never worked.

// The Active AT of the logged-in login (login name = teacher code.gender), or 0.
function dh_referral_my_at_id()
{
	global $user;
	$ids = &drupal_static(__FUNCTION__, array());
	if (empty($user->uid) || !isset($user->name) || $user->name === '')
		return 0;
	if (!isset($ids[$user->uid]))
		$ids[$user->uid] = (int) db_query("select t_id from dh_teacher where t_status = 'Active' and concat(t_code, '.', t_gender) = :name limit 1",
			array(':name' => (string) $user->name))->fetchField();
	return $ids[$user->uid];
}

// Same rule as the lists: a centre's referral for its centre's staff (Centre Referral List); a main-list referral for
// the main list while it shows it (active), and for its own AT in the AT Portal (all tabs).
function dh_referral_photo_access($id)
{
	global $user;
	if (empty($user->uid) || !(is_string($id) || is_int($id)) || !ctype_digit((string) $id))
		return FALSE;
	$r = db_query("select r_center, r_teacher, r_deleted, (r_end >= curdate()) as active from dh_referral where r_id = :id",
		array(':id' => (string) $id))->fetchAssoc();
	if (!$r)
		return FALSE;
	if ((int) $r['r_center'] > 0)
		return user_access('view center referral list') && centre_id_load($r['r_center']) !== FALSE;
	if (user_access('view referral list') && !$r['r_deleted'] && $r['active'])
		return TRUE;
	return user_access('access at portal') && (int) $r['r_teacher'] > 0 && (int) $r['r_teacher'] === dh_referral_my_at_id();
}

// The stored photo of a referral (private://...), or ''.
function dh_referral_photo_uri($id)
{
	return (string) db_query("select coalesce(nullif(ls.s_photo, ''), r.r_photo) from dh_referral r left join dh_student ls on ls.s_id = r.r_student
		where r.r_id = :id", array(':id' => (int) $id))->fetchField();
}

// 'image/jpeg' etc. when the bytes are a picture, else ''.
function dh_referral_photo_mime($bytes)
{
	if (!is_string($bytes) || strlen($bytes) < 12)
		return '';
	$info = @getimagesizefromstring($bytes);
	$mime = $info ? $info['mime'] : '';
	return in_array($mime, array('image/jpeg', 'image/png', 'image/gif', 'image/webp'), TRUE) ? $mime : '';
}

// The photo's bytes: from the server's private folder if it is there (local copies), else from S3. '' if not a picture.
// $fetch is for tests; it is called like s3_get_file().
function dh_referral_photo_bytes($uri, $fetch = NULL)
{
	if (!is_string($uri) || strpos($uri, 'private://') !== 0)
		return '';
	$bytes = '';
	$path = drupal_realpath($uri);
	if ($path && is_file($path) && is_readable($path))
		$bytes = (string) @file_get_contents($path);
	else
	{
		$ret = call_user_func($fetch ? $fetch : 's3_get_file', variable_get('s3_bucket_name', ''), file_uri_target($uri), 'stream');
		if (!empty($ret['success']) && is_string($ret['data']))
			$bytes = $ret['data'];
		else
			watchdog('S3Photo', 'Referral photo not read from S3: @msg', array('@msg' => isset($ret['message']) ? $ret['message'] : ''), WATCHDOG_WARNING);
	}
	return dh_referral_photo_mime($bytes) !== '' ? $bytes : '';
}

// The photo link for a list row (needs r_id and s_photo), or '' when there is no photo. The v= part changes with the
// photo, so a browser never shows an old copy.
function dh_referral_photo_url($r)
{
	if (empty($r['s_photo']))
		return '';
	return url('referral-photo/' . (int) $r['r_id'], array('query' => array('v' => substr(md5($r['s_photo']), 0, 8))));
}

// referral-photo/<id> (access: dh_referral_photo_access): the picture itself, or a bare 404.
function dh_referral_photo_page($id)
{
	$bytes = dh_referral_photo_bytes(dh_referral_photo_uri($id));
	if ($bytes === '')
	{
		drupal_add_http_header('Status', '404 Not Found');
		drupal_add_http_header('Cache-Control', 'private, no-store');
		drupal_send_headers();
		drupal_exit();
	}
	drupal_add_http_header('Content-Type', dh_referral_photo_mime($bytes));
	drupal_add_http_header('Content-Length', strlen($bytes));
	drupal_add_http_header('Cache-Control', 'private, max-age=3600');
	drupal_add_http_header('X-Content-Type-Options', 'nosniff');
	drupal_send_headers();
	print $bytes;
	drupal_exit();
}
