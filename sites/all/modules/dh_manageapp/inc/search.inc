<?php

function dh_manageapp_search_results( $type, $where, $centre, $show_centre_name = False, $excel_file_name = null, $read_only = FALSE, $at_uid = 0 )
{
	global $user;
  	$_SESSION['lasturi'] = $_SERVER['REQUEST_URI'];
	//drupal_add_js(drupal_get_path('module', 'dh_manageapp').'/datatables.min.js' );
	//drupal_add_css(drupal_get_path('module', 'dh_manageapp').'/datatables.min.css' );
	$iPod    = stripos($_SERVER['HTTP_USER_AGENT'],"iPod");
	$iPhone  = stripos($_SERVER['HTTP_USER_AGENT'],"iPhone");
	$iPad    = stripos($_SERVER['HTTP_USER_AGENT'],"iPad");
	drupal_add_css( libraries_get_path("editor"). "/DataTables/datatables.min.css");
	drupal_add_js( libraries_get_path("editor").  "/DataTables/datatables.min.js");
	/* Rich-text editor for the "Add Review" internal note dialog. */
	drupal_add_js( libraries_get_path("ckeditor"). "/ckeditor.js");
	/* Edit-own-review-comment handler (delegated; needs ckeditor + jquery-confirm). */
	drupal_add_js(drupal_get_path('module', 'dh_manageapp').'/js/review-edit.js');
	drupal_add_js(drupal_get_path('module', 'dh_manageapp').'/js/location-common.js');
	/* Age groups line above the table; updated on every redraw (see drawCallback). */
	drupal_add_js(drupal_get_path('module', 'dh_manageapp').'/js/search-age-groups.js');
	/* Red note under the status when the chosen status has no letter (see the .status-select handler). */
	drupal_add_js(drupal_get_path('module', 'dh_manageapp').'/js/search-letter-note.js');
	if ( !($iPad || $iPhone || $iPod) )
	{
		//drupal_add_js( libraries_get_path("editor").  "/DataTables/Buttons-1.5.1/js/buttons.html5.min.js");
		drupal_add_js( libraries_get_path("editor").  "/DataTables/Buttons-1.5.1/js/buttons.print.min.js");
	}

	drupal_add_css( drupal_get_path('module', 'dh_manageapp'). "/css/jquery-confirm.min.css");
	drupal_add_css( drupal_get_path('module', 'dh_manageapp'). "/css/jquery-confirm-responsive.css");
	drupal_add_js( drupal_get_path('module', 'dh_manageapp'). "/js/jquery-confirm.min.js");

	// Searchable (type-to-filter) centre/course dropdowns in the Transfer/Add popup.
	drupal_add_css( drupal_get_path('module', 'dh_manageapp'). "/css/select2.min.css");
	drupal_add_js( drupal_get_path('module', 'dh_manageapp'). "/js/select2.min.js");
	// An OPEN select2 dropdown attaches to <body>; keep it above the jquery-confirm
	// modal (z-index 99999999). Scope to --open only: elevating every idle
	// .select2-container made the on-page "Filter by tag" control poke through the
	// Add Review popup.
	drupal_add_css('.select2-container--open{z-index:999999999}', array('type' => 'inline'));
	// "Filter by tag" multi-select: left-aligned, cleanly-wrapping chips (select2's
	// default float layout mis-aligned wrapped chips), label top-aligned to the box.
	drupal_add_css(
		'.tag-filter-bar{display:flex;align-items:flex-start;gap:8px}'
		. '.tag-filter-bar>b{padding-top:7px;white-space:nowrap}'
		. '.tag-filter-bar .select2-container{vertical-align:top;flex:1 1 auto;max-width:520px}'
		. '.tag-filter-bar .select2-selection--multiple{min-height:34px}'
		. '.tag-filter-bar .select2-selection--multiple .select2-selection__rendered{display:flex;flex-wrap:wrap;justify-content:flex-start;align-items:center;gap:4px;padding:3px 6px;text-align:left}'
		. '.tag-filter-bar .select2-selection__choice{float:none;margin:0}'
		. '.tag-filter-bar .select2-search--inline{float:none}',
		array('type' => 'inline')
	);
	
	drupal_add_css(drupal_get_path('module', 'dh_manageapp').'/css/tables.css' );
	$q = "select td_key, td_val1 from dh_type_detail where td_type='COURSE-SYSTEM-STATUS'";
	$system_statues = db_query($q)->fetchAllKeyed();
	// Certificate action (inc/certificate.inc): not on the read-only AT view.
	$can_cert = !$read_only && user_access('generate certificate');

	$q = "select td_key, td_key from dh_type_detail where td_type='COURSE-STATUS' and td_key != 'Reconfirmation'";
	$statuses = db_query($q)->fetchAllKeyed();
	$statuses[''] = 'Choose';
	$statuses[$system_statues['STATUS-CONFIRMED']] = $system_statues['STATUS-CONFIRMED'];
	$statuses[$system_statues['STATUS-CANCELLED']] = $system_statues['STATUS-CANCELLED'];
	//$statuses[$system_statues['STATUS-ATTENDED']] = $system_statues['STATUS-ATTENDED'];
	$statuses[$system_statues['STATUS-CUSTOM']] = $system_statues['STATUS-CUSTOM'];

	$letters = dh_search_status_letters($centre);
	$letters_json = json_encode($letters);

	// Transfer / Add popup (inc/transfer-add.inc): the same course rule for every centre; Transfer and Add each list
	// only the centres the login may use; the token goes with each Transfer.
	$json_flags = JSON_HEX_TAG | JSON_HEX_AMP | JSON_HEX_APOS | JSON_HEX_QUOT;
	$courses_json = json_encode(dh_xfer_target_courses($centre), $json_flags);
	$centres_j = array();
	foreach (dh_xfer_transfer_centres() as $k => $v)
		$centres_j[] = array('id' => $k, 'name' => $v);
	$centres_json = json_encode($centres_j, $json_flags);
	$centres_add_j = array();
	foreach (dh_xfer_add_centres() as $k => $v)
		$centres_add_j[] = array('id' => $k, 'name' => $v);
	$centres_add_json = json_encode($centres_add_j, $json_flags);
	$xfer_token_json = json_encode(dh_xfer_token(), $json_flags);

	$pagination = db_query("select cs_pagination from dh_center_setting where cs_center=$centre")->fetchField();
	if ($pagination == '')
		$pagination = 'bottom';
	switch ($pagination) {
		case 'top':
			$page_dom = 'lBfr<\"clear\"p>ti';
			break;
		case 'both':
			$page_dom = 'lBfr<\"clear\"p>tip';
			break;
		default:
			$page_dom = 'lBfrtip';
			break;
	}

	if ( $type == 'applicant')
		$q = "select
			c.c_finalized,
			a_id,
			a_type,
			a_center,
			a_course,
			a_conf_no as 'ConfNo',
			concat(a_f_name, ' ',a_m_name, ' ',a_l_name) as 'Full Name',
			a_gender,
			a_status,
			ci.c_name as 'City',
			s.s_name,
			co.c_name as 'Country',
			a_city_str,
			c.c_name,
			a_address,
			a_zip,
			a_email,
			a_phone_home,
			a_phone_office,
			a_phone_mobile,
			a_mob_country,
			a_passport,
			a_voter_id,
			a_pancard,
			a_aadhar,
			a_education,
			a_occupation,
			a_occupation_past,
			a_company,
			a_designation,
			a_department,
			a_emergency_name,
			a_emergency_relation,
			a_emergency_num,
			a_alist,
			a_monk,
			a_uri,
			a_photo,
      a_friend_family_details,
      a_dob,
			TIMESTAMPDIFF( YEAR, a_dob, CURDATE() ) as 'Age',
			a_lang_1,
			a_lang_2,
			a_lang_3,
			a_langs,
			a_lang_discourse,
			a_old,
			a_attended,
			a_internal_note,
			a_willing_to_serve,
			a_extra,
			a_referral,
			c.c_end,
			ac_teen,
			ac_10d,
			ac_stp,
			ac_spl,
			ac_20d,
			ac_30d,
			ac_45d,
			ac_60d,
			ac_tsc,
			ac_teacher,
      ac_teacher_code,
			ac_service,
			aa_left_comment,
			aa_section,
			aa_acco,
			CONCAT( IFNULL(ac_first_year, ''),'-',IFNULL(ac_first_month, ''),'-',IFNULL(ac_first_day, ''), ', ', ac_first_location_str) as 'first_course',
			CONCAT( IFNULL(ac_last_year,''),'-',IFNULL(ac_last_month,''),'-',IFNULL(ac_last_day, ''), ', ', ac_last_location_str) as 'last_course',
			ac_practice_details, 
			ae_desc_physical,
			ae_desc_medication,
			ae_desc_mental,
			CONCAT(IFNULL(ae_desc_other_technique,''), ' ',IFNULL(ae_desc_other_technique_old,'')) as 'ae_desc_other_technique',
			ae_desc_addiction_current,
			ae_pregnant,
			ae_pregnant_detail,
			ae_father,
			ae_mother,
      ae_id_issued,
      ae_id_issued_by,
			ae_parent_course,
			ae_teen_std,
            ae_nationality,
            al_recommending,
            al_recommending_approved,
            al_area_at,
            al_area_at_approved,
            a_created
			from
			dh_applicant
			left join dh_applicant_course ac on (a_id=ac_applicant)
			left join dh_applicant_attended aa on (a_id=aa_applicant)
			left join dh_applicant_extra ae on (a_id=ae_applicant)
            left join dh_applicant_lc al on (a_id=al_applicant)
			left join dh_course c on (a_course=c.c_id)
			left join dh_country co on (a_country=co.c_code)
			left join dh_city ci on a_city=ci.c_id
			left join dh_state s on (a_state=s.s_code and a_country=s.s_country)
			left join dh_center ce on (a_center=ce.c_id)
			where
			$where
			order by
			a_created,
			a_vray_id";
	else
		$q = "select
			c.c_finalized,
			s.s_id as 'a_id',
			'Student' as 'a_type',
			sc_course as 'a_course',
			sc_conf_no as 'ConfNo',
			concat(s_f_name, ' ',s_m_name, ' ',s_l_name) as 'Full Name',
			s_gender as 'a_gender',
			'Attended' as 'a_status',
			ci.c_name as 'City',
			st.s_name,
			co.c_name as 'Country',
			'' as 'a_city_str',
			c.c_name,
			s_address as 'a_address',
			s_zip as 'a_zip',
			s_email as 'a_email',
			s_phone_home as 'a_phone_home',
			s_phone_office as 'a_phone_office',
			s_phone_mobile as 'a_phone_mobile',
			'' as 'a_mob_country',
			s_education as 'a_education',
			s_occupation as 'a_occupation',
			s_occupation_past as 'a_occupation_past',
			s_company as 'a_company',
			s_designation as 'a_designation',
			s_department as 'a_department',
			s_emergency_name as 'a_emergency_name',
			s_emergency_relation as 'a_emergency_relation',
			s_emergency_num as 'a_emergency_num',
			s_alist as  'a_alist',
			s_monk as 'a_monk',
			s_photo as 'a_photo',
			TIMESTAMPDIFF( YEAR, s_dob, CURDATE() ) as 'Age',
			s_lang_1 as 'a_lang_1',
			s_lang_2 as 'a_lang_2',
			s_lang_3 as  'a_lang_3',
			s_langs as 'a_langs',
			1 as 'a_old',
			1 as 'a_attended',
			c.c_end,
			sci_teen as 'ac_teen',
			sci_10d as 'ac_10d',
			sci_stp as 'ac_stp',
			sci_spl as 'ac_spl',
			sci_20d as 'ac_20d',
			sci_30d as 'ac_30d',
			sci_45d as 'ac_45d',
			sci_60d as 'ac_60d',
			sci_tsc as 'ac_tsc',
			sci_teacher as 'ac_teacher',
			CONCAT( IFNULL(sci_first_year, ''),'-',IFNULL(sci_first_month, ''),'-',IFNULL(sci_first_day, ''), ', ', sci_first_location_str) as 'first_course',
			'' as 'ac_practice_details',
			sc_desc_physical as 'ae_desc_physical',
			sc_desc_medication  as 'ae_desc_medication',
			sc_desc_mental as 'ae_desc_mental',
			sc_desc_other_technique as 'ae_desc_other_technique',
			sc_addiction_current 'ae_desc_addiction_current',
			'' as 'ae_pregnant',
			'' as 'ae_pregnant_detail',
			sc_uri as 'a_uri'
			from
			dh_student s
			left join dh_student_course sc on (s.s_id=sc_student)
			left join dh_student_course_input sci on (s.s_id=sci_student)
			left join dh_course c on (sc_course=c.c_id)
			left join dh_country co on (s.s_country=co.c_code)
			left join dh_city ci on s_city=ci.c_id
			left join dh_state st on (s.s_state=st.s_code and s.s_country=st.s_country)
			where
			$where
			order by
			s_f_name";

	//c.c_name as 'last_course'
	//drupal_set_message($q);
//and a_status='Confirmed' 
	if ($user->uid == 1)
	{
		drupal_set_message($q);
	}
	$result = db_query($q);
	$rows = array();
	while( $r = $result->fetchAssoc() )
	{
		unset($rs);
		if (!isset($r['last_course']))
			$r['last_course'] = '';
		$pdf_link = '';
		$rs['allowtransfer'] = 1;
		$rs['type'] = strtolower($r['a_type']);
		$rs['gender'] = (strtoupper($r['a_gender'])=='M')?'Male':'Female';
		$rs['o_n'] = $r['a_old']?"Old":"New";
		$rs['o_n'] .= '<br>'.$rs['gender'];
		// For the Excel export
		$rs['old_new'] = $r['a_old'] ? 'Old' : 'New';
		$rs['sit_serve'] = (strtolower($r['a_type']) == 'sevak') ? 'Server' : 'Student';
		$rs['courseid'] = $r['a_course'];

		$course_type = db_query("SELECT c_course_type, td_key, td_val3 FROM dh_course left join dh_type_detail on c_course_type=td_id where c_id=:c_id", array('c_id'=>$r['a_course']))->fetchAssoc();
		$rs['coursetype'] = (int) $course_type['c_course_type'];

        $LC = false;
		if ($course_type['td_val3'] == 'LC')
        {
			$rs['allowtransfer'] = 0;
            $LC = true;
        }

		$rs['centreid'] = $r['a_center'];
		$rs['finalized'] = $r['c_finalized']?1:0;
		if ( $r['a_attended'] ||  in_array($r['a_status'], array($system_statues['STATUS-LEFT'],$system_statues['STATUS-ATTENDED'] ))  )
			$rs['allowtransfer'] = 0;
		if (date('Y-m-d') > $r['c_end'])
			$rs['allowtransfer'] = 0;
		// Certificate (inc/certificate.inc): attended student or server, from Day 1, real course types.
		$rs['cert'] = ($can_cert && dh_cert_eligible($r)) ? 1 : 0;
		if ( $r['a_uri'] <> '' )
		{
			//$pdf_link = '&nbsp;('.l("PDF", file_create_url($r['a_uri']), array('attributes' => array("target" => "_blank") ) ).')';
			$pdf_link = '&nbsp;('.l("PDF", "show-application/".$r['a_id'], array('attributes' => array("target" => "_blank") ) ).')';
		}
		$rs['aid'] = $r['a_id'];
		$rs['changestatus'] = '' ;
		$rs['name'] = _ma_make_link($r['Full Name'],'app/'.$r['a_id'].'/edit').$pdf_link;
		$rs['name'] .= '&nbsp;('.l("View", "application-view/".$r['a_id'], array('attributes' => array("target" => "_blank"))).')';
		if ($rs['type'] == 'sevak')
			$rs['name'] .= ' (Sevak)';
		if ($r['ac_teacher'] == 1)
    {
      if($r['ac_teacher_code'])
        $rs['name'] .= ' (AT, '.stristr($r['ac_teacher_code'], '-', true).')';
      else
        $rs['name'] .= ' (AT)';
    }
		if ( in_array($r['ConfNo'], array('NF', 'OF', 'NF0', 'OF0')) )
			$r['ConfNo'] = '';
		$temp = explode(" / ", $r['c_name']); unset($temp[0]);
		$rs['course'] = implode(" / ", $temp);
		if ($show_centre_name)
			$rs['course'] = $r['c_name'];
		$rs['status'] = $r['a_status'].($r['ConfNo']?" (".$r['ConfNo'].")":"");
		$rs['app_status'] = $r['a_status'];
		$rs['confno'] = $r['ConfNo'];
		if ($r['City'] == '')
			$r['City'] = $r['a_city_str'];
		$rs['location'] =  $r['City'].', '.$r['s_name'].', '.$r['Country'];
		$rs['city'] = $r['City'];
		$rs['state'] = $r['s_name'];
		$rs['country'] = $r['Country'];
		$rs['pin'] = $r['a_zip'];
    $rs['dob'] = $r['a_dob'];
		$rs['age'] = $r['Age'];
		$rs['address'] = $r['a_address'];//." - ".$r['a_zip'];			
		$mobile = dh_format_mobile($r['a_mob_country'], $r['a_phone_mobile']);
		$rs['contact'] = '<label>H:&nbsp;</label>'.$r['a_phone_home']." <label>M:&nbsp;</label>".$mobile." <label>O:&nbsp;</label>".$r['a_phone_office']." <label>Email:&nbsp;</label>".$r['a_email'];
		$rs['contact_home'] = $r['a_phone_home'];
		$rs['contact_mobile'] = $mobile;
		$rs['contact_mobile_raw'] = trim((string) $r['a_phone_mobile']);
		$rs['contact_office'] = $r['a_phone_office'];
		$rs['contact_email'] = $r['a_email'];
		$rs['occupation'] = $r['a_occupation'];
		$rs['designation'] = $r['a_designation'];
		$rs['company'] = $r['a_company'];
		$rs['emergency_name'] = $r['a_emergency_name'];
		$rs['emergency_relation'] = $r['a_emergency_relation'];
		$rs['emergency_num'] = $r['a_emergency_num'];

		if (isset($r['a_lang_discourse']))
			$rs['lang_discourse'] = $r['a_lang_discourse'];
		else
			$rs['lang_discourse'] = "";

		$rs['friend_family'] = $r['a_friend_family_details'];
    $rs['note'] = $r['a_internal_note'];
		$rs['willingtoserve'] = $r['a_willing_to_serve']?"Yes":"No";
		$rs['extra'] = $r['a_extra'];
		$rs['monk'] = $r['a_monk'];
		$rs['physical'] = $r['ae_desc_physical']?$r['ae_desc_physical']:"";
		$rs['mental'] = $r['ae_desc_mental']?$r['ae_desc_mental']:"";
		$rs['medication'] = $r['ae_desc_medication']?$r['ae_desc_medication']:"";
		$rs['addiction'] = $r['ae_desc_addiction_current']?$r['ae_desc_addiction_current']:"";
		$rs['othertechnique'] = trim($r['ae_desc_other_technique'])?$r['ae_desc_other_technique']:"";
		$rs['pregnant'] = $r['ae_pregnant']?'Yes':'No';
    $rs['id_issued_date'] = $r['ae_id_issued'];
    $rs['id_issued_by'] = $r['ae_id_issued_by'];
    $rs['nationality'] = $r['ae_nationality'];

		if ($r['ae_pregnant'] && ( ! in_array(strtolower($r['ae_pregnant_detail']), array("-", "no")) ) )
			$rs['pregnant'] .= '&nbsp;( '.$r['ae_pregnant_detail'].' months )';

		$temp = "";
		$rs['eocd'] = $r['a_education']." / ".$r['a_occupation']." / ".$r['a_designation']." / ".$r['a_company'].'<div class="amcha-small">'.$rs['course'].'</div><br>'.($rs['physical']?'<div class="blue">Phy</div>&nbsp;|&nbsp;':"").($rs['mental']?'<div class="red">Mental</div>&nbsp;|&nbsp;':"").($rs['addiction']?'<div class="green">Intox</div>&nbsp;|&nbsp;':"").($rs['othertechnique']?'<div class="purple">Oth-Med</div>&nbsp;|&nbsp;':"").($r['ae_pregnant']?'<div class="pink">Preg</div>&nbsp;|&nbsp;':"").($r['a_alist']?'<div class="black">A-List</div>&nbsp;|&nbsp;':"").($r['a_monk']?'<div class="ochre">Monk</div>&nbsp;|&nbsp;':"");


		$rs['course_teen'] = $r['ac_teen']?$r['ac_teen']:"0";
		$rs['course_10d'] = $r['ac_10d']?$r['ac_10d']:"0";
		$rs['course_stp'] = $r['ac_stp']?$r['ac_stp']:"0";
		$rs['course_spl'] = $r['ac_spl']?$r['ac_spl']:"0";
		$rs['course_20d'] = $r['ac_20d']?$r['ac_20d']:"0";
		$rs['course_30d'] = $r['ac_30d']?$r['ac_30d']:"0";
		$rs['course_45d'] = $r['ac_45d']?$r['ac_45d']:"0";
		$rs['course_60d'] = $r['ac_60d']?$r['ac_60d']:"0";
		$rs['course_tsc'] = $r['ac_tsc']?$r['ac_tsc']:"0";
		$rs['course_seva'] = $r['ac_service']?$r['ac_service']:"0";
		$rs['left_reason'] = $r['aa_left_comment'];
		$rs['section'] = ($r['aa_section'] && strtolower($r['aa_section']) <> 'null')?$r['aa_section']:"NA";
		$rs['acc'] = ($r['aa_acco'] && strtolower($r['aa_acco']) <> 'null')?$r['aa_acco']:"NA";

		$rs['first_course'] = $rs['last_course'] = '';
		if ($r['a_old'])
		{
			$rs['course_others'] = $r['ac_stp']+$r['ac_spl']+$r['ac_20d']+$r['ac_30d']+$r['ac_45d']+$r['ac_60d']+$r['ac_tsc'];
			$rs['first_course'] = $r['first_course'];
			$rs['last_course'] = $r['last_course'];
			$rs['practice_details'] = $r['ac_practice_details'];
		}
		else
			$rs['course_others'] = "0";
		$rs['Education'] = $r['a_education'];
		$rs['Company'] = $r['a_company'];
		$rs['Dept'] = $r['a_department'];
		$rs['Occ'] = $r['a_occupation'];
		if ($r['a_occupation'] == '')
			$rs['Occ'] = $r['a_occupation_past'];
		$rs['Designation'] = $r['a_designation'];
		$rs['lang'] = trim($r['a_lang_1']." ".$r['a_lang_2']. " ".$r['a_lang_3']." ".$r['a_langs']);
		$rs['alist'] = $r['a_alist'];
		
		$rs['photo'] = '';
		if ( $r['a_photo'] <> '')
		{
			//$rs['photo'] = file_create_url($r['a_photo']);
			$rs['photo'] = file_create_url("show-photo/".$r['a_id']);
		}
		$rs['passport'] = $r['a_passport'];
		$rs['voterid'] = $r['a_voter_id'];
		$rs['pancard'] = $r['a_pancard'];
		$rs['aadhar'] = $r['a_aadhar'];

        $rs['long_course'] = $LC;
        $rs['reco_t'] = $r['al_recommending'];
        $rs['reco_status'] = $r['al_recommending_approved'];
        $rs['area_t'] = $r['al_area_at'];
        $rs['area_status'] = $r['al_area_at_approved'];
        // For the "R-AT Review" warning: the AT who transferred this application, while still the recommending AT.
        $rs['transfer_at'] = $LC ? dh_lc_transfer_warning_at($r) : '';

        $rs['app_created'] = $r['a_created'];


		$rs['referral'] = $r['a_referral']?1:0;
		if ($r['a_referral'])
		{
			$q = "select
        concat(ifnull(t_f_name, ''), ' ', ifnull(t_l_name, ''), ' (', t_code, ')') as teacher,
        t_id as teacher_id,
        r.*
        from dh_referral r left join dh_teacher t on r.r_teacher=t.t_id where r_id=".$r['a_referral'];

			$r_ref = db_query($q)->fetchAssoc();

			// "Referral-List" flag: shown only while the referral is still valid
			// (today <= r_end), independent of course-level match. Links to the
			// matching referral list (center or AT), pre-filtered to this referral.
			if (dh_referral_end_ok($r_ref['r_end']))
			{
				$ref_path = $r_ref['r_center'] ? 'center-referral/'.$r_ref['r_center'] : 'referral/'.$centre;
				$rs['eocd'] .= '<div class="red">'.l('Referral-List', $ref_path, array('query' => array('ref' => $r['a_referral']), 'attributes' => array('target' => '_blank', 'style' => 'color:inherit'))).'</div>';
			}

      $show_referral = 0;

      $course_level = array(
        "10-Day" => 1,
        "10-DayExecutive" => 1,
        "Satipatthana" => 2,
        "10-DaySpecial" => 3,
        "TSC" => 4,
        "20-DayOSC" => 5,
        "30-DayOSC" => 6,
        "45-DayOSC" => 7,
        "60-DayOSC" => 8,
      );

      if (!array_key_exists($course_type['td_key'], $course_level))
        $course_level[$course_type['td_key']] = 0;

      if( $r_ref["r_listed_10d"] )
        $show_referral = 1;
      elseif( $r_ref["r_listed_10d_seva"] && strtolower($rs['type']) == "sevak" )
        $show_referral = 1;
      elseif( $r_ref["r_listed_stp"] &&  $course_level[$course_type['td_key']] >= 2)
        $show_referral = 1;
      elseif( $r_ref["r_listed_spl"] &&  $course_level[$course_type['td_key']] >= 3)
        $show_referral = 1;
      elseif( $r_ref["r_listed_tsc"] &&  $course_level[$course_type['td_key']] >= 4)
        $show_referral = 1;
      elseif( $r_ref["r_listed_20d"] &&  $course_level[$course_type['td_key']] >= 5)
        $show_referral = 1;
      elseif( $r_ref["r_listed_30d"] &&  $course_level[$course_type['td_key']] >= 6)
        $show_referral = 1;
      elseif( $r_ref["r_listed_45d"] &&  $course_level[$course_type['td_key']] >= 7)
        $show_referral = 1;
      elseif( $r_ref["r_listed_60d"] &&  $course_level[$course_type['td_key']] >= 8)
        $show_referral = 1;
      elseif( $r_ref["r_listed_lc_seva"] && strtolower($rs['type']) == "sevak" &&  $course_level[$course_type['td_key']] >= 3)
        $show_referral = 1;

      if( dh_referral_end_ok($r_ref['r_end']) && $show_referral)
      {
        $rs['ref_reason'] = $r_ref['r_reason'];
        $rs['ref_start'] = $r_ref['r_start'];
        $rs['ref_end'] = $r_ref['r_end'];

        if($r_ref['r_center'])
        {
           $rs['ref_listed_by'] = $r_ref['r_listed_by'];
           $rs['ref_listed_title'] = "Center RefListed by:";
           $rs['special_list'] = "Not Applicable";
        }
        else
        {
          $rs['ref_listed_title'] = "Referring AT:";
          $rs['ref_listed_by'] = "";

          if($r_ref['teacher_id'])
            $rs['ref_listed_by'] = '<a href="#" id="'.$r_ref['teacher_id'].'" class="get-at-info" >'.$r_ref['teacher'].'</a>';

            if ($r_ref['r_special'])
                $rs['special_list'] = "Yes";
            else
                $rs['special_list'] = "No";
        }

        $listed_for = "";
        $temp = array('10d', 'stp', 'spl', '20d', '30d', '45d', '60d', 'tsc', '10d_seva', 'lc_seva', 'longseva');
        foreach( $temp as $a )
          if ($r_ref['r_listed_'.$a])
            $listed_for .= strtoupper($a)." | ";
        $rs['ref_listed_for'] = $listed_for;
      }
      else
      {
        $rs['referral'] = 0;
      }


			
		}

		// An empty box shows blank on the page, never "null" or "undefined": every value sent is text.
		if (!isset($rs['practice_details']))
			$rs['practice_details'] = '';
		foreach ($rs as $k => $v)
			if ($v === NULL)
				$rs[$k] = '';
		//$rows[] = array_values($rs);
		$rows[] = $rs;
	}

	// Application tags: append tag chips + an inline picker to the flags column
	// (eocd), where the referral flag also lives. No new column, so the Excel
	// export column mapping is untouched. Gated by 'use tag'.
	if ( user_access('use tag') && !empty($rows) )
	{
		drupal_add_css(drupal_get_path('module', 'dh_manageapp') . '/css/tags.css');
		$aids = array();
		foreach ($rows as $row) { if (isset($row['aid'])) $aids[] = $row['aid']; }
		$app_tags = array();
		if ($aids)
		{
			$tscope = _dh_tag_scope_where('t.', $at_uid);
			$res = db_query(
				"SELECT at.at_application, t.t_id, t.t_name, t.t_color, t.t_system
				 FROM dh_application_tag at JOIN dh_tag t ON at.at_tag = t.t_id
				 WHERE at.at_deleted = 0 AND t.t_deleted = 0 AND $tscope AND at.at_application IN (:aids)
				 ORDER BY t.t_system DESC, t.t_name",
				array(':aids' => $aids)
			);
			foreach ($res as $tr) { $app_tags[$tr->at_application][] = $tr; }
		}
		// Distinct tags actually present on this result set (for the filter dropdown).
		$present_tags = array();
		foreach ($app_tags as $tgs)
			foreach ($tgs as $tg)
				$present_tags[$tg->t_id] = array('t_id' => $tg->t_id, 't_name' => $tg->t_name, 't_color' => $tg->t_color, 't_system' => (int) $tg->t_system);
		$present_tags = array_values($present_tags);
		// System tags first, then alphabetical.
		usort($present_tags, function ($a, $b) {
			if ($a['t_system'] != $b['t_system']) { return $b['t_system'] - $a['t_system']; }
			return strcasecmp($a['t_name'], $b['t_name']);
		});
		// Collapsed per-row tag activity panels, fetched in one batched query.
		$act_map = _dh_tag_activity_bulk($aids, $at_uid);
		foreach ($rows as $i => $row)
		{
			$aid = $row['aid'];
			$chips = '';
			if (isset($app_tags[$aid]))
			{
				foreach ($app_tags[$aid] as $tg)
				{
					$sys = !empty($tg->t_system);
					$x = $sys ? '' : '<span class="tag-x" title="Remove">&times;</span>';
					$chips .= '<span class="tag-chip' . ($sys ? ' tag-system' : '') . '" data-tid="' . $tg->t_id
						. '"' . ($sys ? ' title="' . check_plain(t('System tag (auto-applied)')) . '"' : '')
						. ' style="' . _dh_tag_chip_style($tg->t_color) . '">'
						. check_plain($tg->t_name) . $x . '</span>';
				}
			}
			$activity = isset($act_map[$aid]) ? $act_map[$aid] : '';
			// Full-width strip injected under the row by the DataTable drawCallback,
			// so tags use the whole row width instead of the narrow eocd column.
			$rows[$i]['tag_block'] = '<div class="app-tags" data-aid="' . $aid . '">' . $chips
				. '<span class="tag-add-btn" title="Add tag">+ tag</span>' . $activity . '</div>';
			// Hidden data field (not a column) used by the client-side tag filter.
			$rows[$i]['tag_ids'] = isset($app_tags[$aid]) ? implode(',', array_map(function ($tg) { return $tg->t_id; }, $app_tags[$aid])) : '';
		}

		$centre_tags_json = json_encode(_dh_tag_center_tags($centre, $at_uid));
		$present_tags_json = json_encode($present_tags);
		$app_tag_url = url('app-tag/' . $centre . '/handler');
		$tags_page_url = url('tags/' . $centre);
		$tags_handler_url = url('tags/' . $centre . '/handler');
		// In AT context an AT may create their own private tags (use tag + serves
		// centre); centre staff need 'create tag'.
		$can_create_tag = ($at_uid > 0) ? 1 : (user_access('create tag') ? 1 : 0);
		$palette_json = json_encode(_dh_tag_palette());
		drupal_add_js('
		(function ($) {
			$(document).ready(function () {
				var centreTags = ' . $centre_tags_json . ';
				var tagScope = "' . ($at_uid > 0 ? 'at' : '') . '";
				var tagUrl = "' . $app_tag_url . '";
				var tagsPageUrl = "' . $tags_page_url . '";
				var tagsHandlerUrl = "' . $tags_handler_url . '";
				var canCreateTag = ' . $can_create_tag . ';
				var palette = ' . $palette_json . ';
				// Client-side "Filter by tag": hide rows lacking the chosen tag via a
				// DataTables custom filter (no server round-trip, no new column). Only
				// tags actually present on a row are offered, each shown with its colour.
				function fmtTag(opt) {
					if (!opt.id) { return opt.text; }
					if (opt.id === "__none__") { return $("<span class=\"tag-opt\"></span>").append(document.createTextNode(opt.text)); }
					var color = $(opt.element).data("color") || "#607d8b";
					return $("<span class=\"tag-opt\"><span class=\"tag-dot\" style=\"background:" + color + "\"></span></span>").append(document.createTextNode(opt.text));
				}
				var filterTags = ' . $present_tags_json . ';
				if (filterTags.length) {
					// Multi-select: pick any number of tags (OR match); "No tags" matches untagged.
					var $ff = $("<select id=\"tag-filter-select\" class=\"tag-filter-select no-print\" multiple=\"multiple\"></select>");
					$ff.append($("<option>").attr("value", "__none__").text("No tags"));
					filterTags.forEach(function (t) { $ff.append($("<option>").attr("value", t.t_id).attr("data-color", t.t_color).text(t.t_name)); });
					$("#table-applicants").before($("<div class=\"tag-filter-bar no-print\" style=\"margin:6px 0 16px\">").append("<b>Filter by tag:</b> ").append($ff));
					if ($.fn.select2) { $ff.select2({ width: "100%", multiple: true, allowClear: true, placeholder: "All applications", templateResult: fmtTag, templateSelection: fmtTag }); }
				}
				$.fn.dataTable.ext.search.push(function (settings, data, dataIndex) {
					if (settings.nTable.id !== "table-applicants") { return true; }
					var vals = $("#tag-filter-select").val() || [];
					if (!vals.length) { return true; }
					var row = settings.aoData[dataIndex]._aData;
					var ids = (row && row.tag_ids) ? String(row.tag_ids).split(",").filter(function (x) { return x !== ""; }) : [];
					if (vals.indexOf("__none__") >= 0 && ids.length === 0) { return true; }
					for (var i = 0; i < vals.length; i++) { if (vals[i] !== "__none__" && ids.indexOf(String(vals[i])) >= 0) { return true; } }
					return false;
				});
				$(document).on("change", "#tag-filter-select", function () {
					if ($.fn.dataTable.isDataTable("#table-applicants")) { $("#table-applicants").DataTable().draw(); }
				});
				function esc(s){ return $("<span>").text(s).html(); }
				function chipStyle(bg){ bg=(bg||"").replace("#",""); if(bg.length===3){bg=bg[0]+bg[0]+bg[1]+bg[1]+bg[2]+bg[2];} if(bg.length!==6){bg="607d8b";} var r=parseInt(bg.substr(0,2),16),g=parseInt(bg.substr(2,2),16),b=parseInt(bg.substr(4,2),16); function hx(x){x=Math.max(0,Math.min(255,Math.round(x)));var s=x.toString(16);return s.length<2?"0"+s:s;} function mix(a,t){return a+(255-a)*t;} function lin(v){v/=255;return v<=0.03928?v/12.92:Math.pow((v+0.055)/1.055,2.4);} var back="#"+hx(mix(r,0.85))+hx(mix(g,0.85))+hx(mix(b,0.85)); var bord="#"+hx(mix(r,0.45))+hx(mix(g,0.45))+hx(mix(b,0.45)); var tr=r,tg=g,tb=b; for(var i=0;i<40;i++){var L=0.2126*lin(tr)+0.7152*lin(tg)+0.0722*lin(tb);if(L<=0.10)break;tr*=0.92;tg*=0.92;tb*=0.92;} var fore="#"+hx(tr)+hx(tg)+hx(tb); return "background:"+back+";color:"+fore+";border:1px solid "+bord; }
				function chipHtml(t){ return "<span class=\"tag-chip\" data-tid=\"" + t.t_id + "\" style=\"" + chipStyle(t.t_color) + "\">" + esc(t.t_name) + "<span class=\"tag-x\" title=\"Remove\">&times;</span></span>"; }
				// Keep the DataTables row-data in sync after a tag add/remove, so a
				// later redraw (status change, sort, paginate, tag filter) rebuilds the
				// tag strip from the updated tags instead of the stale page-load snapshot.
				function dhSyncRowTags(aid, box){
					if (!$.fn.dataTable || !$.fn.dataTable.isDataTable("#table-applicants")) { return; }
					var mainrow = $("#table-applicants tbody tr[data-urow=\"" + aid + "\"]").not(".tag-strip").first();
					if (!mainrow.length) { return; }
					var d = $("#table-applicants").DataTable().row(mainrow).data();
					if (!d) { return; }
					d.tag_block = box[0].outerHTML;
					d.tag_ids = box.find(".tag-chip[data-tid]").map(function(){ return String($(this).data("tid")); }).get().join(",");
				}
				$(document).on("click", ".app-tags .tag-x", function (e) {
					e.stopPropagation();
					var chip = $(this).closest(".tag-chip"), box = chip.closest(".app-tags");
					var name = chip.clone().children().remove().end().text().replace(/×/g, "").trim();
					var doRemove = function () {
						$.post(tagUrl, { op: "unassign", tag: chip.data("tid"), application: box.data("aid"), scope: tagScope }, function (j) {
							if (j.status) { chip.remove(); dhSyncRowTags(box.data("aid"), box); } else { ($.alert ? $.alert(j.msg) : alert(j.msg)); }
						}, "json");
					};
					if ($.confirm) { $.confirm({ title: "Remove tag", content: "Remove tag \"" + name + "\" from this applicant?", buttons: { remove: { text: "Remove", btnClass: "btn-red", action: doRemove }, cancel: function () {} } }); }
					else if (confirm("Remove tag \"" + name + "\" from this applicant?")) { doRemove(); }
				});
				$(document).on("click", ".app-tags .tag-add-btn", function (e) {
					e.stopPropagation();
					var box = $(this).closest(".app-tags"), aid = box.data("aid"), assigned = {};
					box.find(".tag-chip").each(function () { assigned[$(this).data("tid")] = 1; });
					function assignTag(t) {
						$.post(tagUrl, { op: "assign", tag: t.t_id, application: aid, scope: tagScope }, function (j) {
							if (j.status) { box.find(".tag-add-btn").before(chipHtml(t)); dhSyncRowTags(aid, box); } else { ($.alert ? $.alert(j.msg) : alert(j.msg)); }
						}, "json");
					}
					var avail = centreTags.filter(function (t) { return !assigned[t.t_id] && !(+t.t_system); });
					var chips = avail.map(function (t) {
						return "<span class=\"tag-chip tag-pick-opt\" data-tid=\"" + t.t_id + "\" data-name=\"" + esc(t.t_name) + "\" data-color=\"" + t.t_color + "\" style=\"" + chipStyle(t.t_color) + ";cursor:pointer\">" + esc(t.t_name) + "</span>";
					}).join(" ");
					var content = "<div class=\"tag-pick\">" + (chips || "<em>No unused tags.</em>") + "</div>"
						+ (canCreateTag ? "<div class=\"tag-new-wrap\"><button type=\"button\" class=\"tag-new-btn\">+ New tag</button></div>" : "");
					if (!$.confirm) { return; }
					$.confirm({
						title: "Add tag",
						content: content,
						buttons: { cancel: function () {} },
						onContentReady: function () {
							var self = this;
							self.$content.on("click", ".tag-pick-opt", function () {
								assignTag({ t_id: $(this).data("tid"), t_name: $(this).data("name"), t_color: $(this).data("color") });
								self.close();
							});
							self.$content.on("click", ".tag-new-btn", function () {
								var sw = palette.map(function (c) { return "<span class=\"tag-swatch\" data-color=\"" + c + "\" style=\"background:" + c + "\"></span>"; }).join("");
								var selColor = palette[0];
								$.confirm({
									title: "New tag",
									content: "<input type=\"text\" id=\"new-tag-name\" placeholder=\"Tag name\" maxlength=\"100\" style=\"width:100%;padding:4px 6px\"><div class=\"tag-swatches\" style=\"margin-top:12px\">" + sw + "</div>",
									buttons: {
										create: { text: "Create", btnClass: "btn-blue", action: function () {
											var d2 = this, name = $.trim(d2.$content.find("#new-tag-name").val());
											if (!name) { d2.$content.find("#new-tag-name").focus(); return false; }
											var cc = d2.$content.find(".tag-swatch.sel").data("color") || selColor;
											$.post(tagsHandlerUrl, { op: "create", name: name, color: cc, scope: tagScope }, function (j) {
												if (j.status) { var t = { t_id: j.tag.t_id, t_name: j.tag.t_name, t_color: j.tag.t_color }; centreTags.push(t); assignTag(t); d2.close(); self.close(); }
												else { ($.alert ? $.alert(j.msg) : alert(j.msg)); }
											}, "json");
											return false;
										} },
										cancel: function () {}
									},
									onContentReady: function () {
										var d = this;
										d.$content.find(".tag-swatch").first().addClass("sel");
										d.$content.on("click", ".tag-swatch", function () { d.$content.find(".tag-swatch").removeClass("sel"); $(this).addClass("sel"); selColor = $(this).data("color"); });
										d.$content.find("#new-tag-name").focus();
									}
								});
							});
						}
					});
				});
			});
		})(jQuery);
		', 'inline');
	}

	//$header = array('Detail', 'Applicant Name', 'Course Name', 'Status', 'ConfNo' , 'Gender', 'Country/State/City', 'Age');
	$header = array();
	$attributes = array('id' => 'table-applicants');
	$out = theme('table', array('header' => $header, 'rows' => array(), 'attributes' => $attributes));
	$data = json_encode($rows);

	if ( user_access('change status') && !$read_only)
	{
		$status_select = '<option value="" selected="selected">Choose</option>';
		foreach ($statuses as $key => $value) 
		{
			if ($key <> '')
				$status_select .= '<option value="'.$key.'">'.$value.'</option>';
		}


		$status_action = ' if (data.finalized) return "NA"; 
			else  
			{
				var tmp = "";
				if (data.app_status == "R-ATReview" || data.app_status == "A-ATReview")
				{
					var t = "Rejected-"+data.app_status[0]+"-AT";
					return "<select id=\"new-status-"+data.aid+"\" name=\"newstatus"+data.aid+"\" class=\"status-select\"><option value=\"\">Choose</option><option value=\"Approved\">Approved</option><option value=\""+t+"\">Rejected</option>"+(data.app_status == "A-ATReview" ? "<option value=\"SendBack-R-AT\">Send back to R-AT</option>" : "")+"<option value=\"Cancelled\">Cancelled</option><option value=\"Custom\">Custom</option></select><div class=\"sub-letter-"+data.aid+"\" subletter=\"\"></div><button type=\"button\" class=\"update-status\" id=\"btn-"+data.aid+"\">Update</button>";
				}
				else if (data.app_status == "R-ATTransfer")
				{
					var t = "R-ATReview";
					return "<select id=\"new-status-"+data.aid+"\" name=\"newstatus"+data.aid+"\" class=\"status-select\"><option value=\"\">Choose</option><option value=\"R-ATReview\">R-AT Review</option><option value=\"Cancelled\">Cancelled</option><option value=\"Custom\">Custom</option></select><div class=\"sub-letter-"+data.aid+"\" subletter=\"\"></div><button type=\"button\" class=\"update-status\" id=\"btn-"+data.aid+"\">Update</button>";

				}
                else if (data.long_course && data.reco_status != "Approved" && data.app_status != "R-ATReview" && data.app_status != "R-ATTransfer")
                {
                    return "NA";
                }
                else if (data.long_course && data.reco_status == "Approved" && data.area_status != "Approved" && data.app_status != "A-ATReview")
                {
                    return "NA";
                }
				if (data.app_status == "Confirmed" || data.app_status == "ReConfirmation")
				{
					 tmp = "<option value=\"ReConfirmation\">ReConfirmation</option><option value=\"Expected\">Expected</option>";
				}
				return "<select id=\"new-status-"+data.aid+"\" name=\"newstatus"+data.aid+"\" class=\"status-select\">'.addslashes($status_select).'"+tmp+"</select><div class=\"sub-letter-"+data.aid+"\" subletter=\"\"></div><button type=\"button\" class=\"update-status\" id=\"btn-"+data.aid+"\">Update</button>";
			}
			';
	}
	else
		$status_action = 'return "No access";';

	
//	$add_action = 'return "<a href=\"#\" action=\"Add\" class=\"applicant-add\">Add</a>";';

	if ((user_access('transfer course')) || (user_access('add application')) || (user_access('delete application')) || (user_access('add applicant review')) || $can_cert)
	{
		$action_select = '<option value=\"\" selected=\"selected\">Choose</option>';
		$actions = array();
		if (user_access("transfer course")) {
			$action_select .='<option value=\"Transfer\" >Transfer</option>';
			$actions[] = "Transfer";
		}
		if (user_access("add application")) {
			$action_select .='<option value=\"Add\">Add</option>';
			$actions[] = "Add";
		}
		if (user_access("manage referral list")) {
			$action_select .='<option value=\"Add-referral\">Add Referral</option>';
			$actions[] = "Add Referral";
		}
		if (user_access("manage center referral list")) {
			$action_select .='<option value=\"Add-center-referral\">Add Center Referral</option>';
			$actions[] = "Add Center Referral";
		}
		if (user_access("delete application")) {
			$action_select .='<option value=\"Delete\">Delete</option>';
			$actions[] = "Delete";
		}
        if ($LC)
        {
            $action_select .='<option value=\"Send LC Review Email\">Send LC Review Email</option>';
            $actions[] = "Send LC Review Email";
        }
        if ($can_cert)
            $actions[] = "Certificate";   // shown per row only when the row is eligible (row.cert)
		//$action = 'return "<select id=\"action-type\" class=\"action-select\">'.$action_select.'</select>";';
		// Read-only surface (AT portal): drop all write actions (transfer/add/
		// referral/delete/Send-LC-Review-Email). "Add Review" stays — it is gated
		// separately via $can_add_review below.
		if ($read_only) { $actions = array(); }
		$action = implode("," , $actions);
//		$action_select .='<option value="Add">'.$add_action.'</option>';
		//$action_select .= 'return "<a href=\"#\" action=\"Transfer\" class=\"course-transfer\">Transfer</a>";';
	}
	else
		$action = '';
		//$action = 'return "No access"';

	// AT Portal list (read-only): the only action is "Add Referral". It opens the teacher's
	// own referral form with this student's details filled in; that form checks the student
	// is in one of the teacher's courses (dh_addedit_referral).
	if ($read_only)
		$action = user_access('add referral list') ? 'Add Referral' : '';
	$referral_add_url = $read_only ? '/at-portal/referral/add' : '/referral/'.arg(1).'/add';
	$can_add_review = user_access('add applicant review') ? 1 : 0;


	$button_access = '';
    $excel_file_name = ($excel_file_name)?$excel_file_name:"Student Data";
	if (user_access('export data') && !$read_only)
		if ( !($iPad || $iPhone || $iPod) )
			$button_access = '                        
				$.extend( true, {}, buttonCommon, {
      			    extend: "excelHtml5",
	            	title: "'.$excel_file_name.'"
				} )
			';

	//$allow_other_centers = user_access('access other center courses')?1:0; 

/*

	            $.extend( true, {}, buttonCommon, {
	                extend: "pdfHtml5",
	            	title: "A-List"
				} ),


 */
	//$out .= '<div id="replace-me"></div>';
	$js = '
		/* Message for a failed button request (Update, Delete, Send LC Review Email, Transfer).
		   Status 0 = no reply at all (network, or blocked in the browser). Never use a single quote in this JS. */
		function dhAjaxFailMsg( what, jqxhr, textStatus ) {
			var status = ( jqxhr && jqxhr.status ) ? jqxhr.status : 0;
			var reason;
			if ( !status ) {
				if ( navigator.onLine === false )
					reason = "Your computer is not connected to the internet.";
				else
					reason = "Could not reach DIPI (no reply from the server).";
			}
			else if ( status == 403 || status == 404 )
				reason = "DIPI refused the request (" + status + "). You may have been logged out.";
			else if ( textStatus == "parsererror" )
				reason = "DIPI sent back an unexpected reply.";
			else
				reason = "DIPI gave an error (" + status + ( jqxhr.statusText ? " " + jqxhr.statusText : "" ) + ").";
			return what + " could not be confirmed.\n\n" + reason +
				"\n\nPlease reload the page and check before you try again, so nothing is done twice.";
		}

		function format ( d ) {
			var pregnant = "", photo = "", referral = "", left_reason = "";
            var long_course = "";
			
			if (d.gender == "Female")
			{
 			    pregnant =   "<label>Pregnant:</label>"+
		                "<br>"+d.pregnant;
			}
			if ( d.photo )
			{
				photo = "<td rowspan=3><img width=\"150\" src=\""+d.photo+"\" /></td>";
			}
			if ( d.left_reason )
			{
				left_reason = "<td><label>Left Reason:</label><br>"+d.left_reason+"</td>";
			}
			if ( parseInt(d.referral) > 0  )
			{
				referral = "<tr><td class=\"referral\"><label>"+d.ref_listed_title+"</label></td><td class=\"referral\">"+d.ref_listed_by+"</td>"+
					"<td class=\"referral\"><label>From:</label></td><td class=\"referral\">"+d.ref_start+"</td>"+
					"<td class=\"referral\"><label>To:</label></td><td class=\"referral\">"+d.ref_end+"</td></tr>"+
					"<tr><td class=\"referral\"><label>Reason:</label></td><td class=\"referral\">"+d.ref_reason+"</td>"+
					"<td class=\"referral\"><label>Listed For:</label></td><td class=\"referral\" colspan=\"3\">"+d.ref_listed_for+"</td></tr>"
                    +"<tr><td class=\"referral\"><label>In Special List:</label></td><td class=\"referral\">"+d.special_list+"</td></tr>";
			}
            if ( d.long_course )
            {
                long_course = "<tr><td colspan=2> <label>RecoAT:</label> "+d.reco_t+(d.reco_status ? " ("+d.reco_status+")" : "")+"</td><td colspan=3><label>AreaT:</label> "+d.area_t+(d.area_status ? " ("+d.area_status+")" : "")+"</td></tr>";
            }
		    return "<div class=\"slider\">"+
		        "<table cellpadding=\"5\" cellspacing=\"0\" border=\"0\" style=\"padding-left:50px;\">"+
		            "<tr>"+
		            "<td colspan=6><div class=\"clarification-response-"+d.aid+"\">Loading Clarification Data...</div></td>"+
		            "</tr>"+ referral + long_course +
		            "<tr>"+
		                "<td colspan=\"5\">"+d.address+", "+d.location+" / "+d.contact+"</td>"+
		             "</tr>"+
		            "<tr>"+
			            "<td><label>Courses:</label>"+
		                "<table><tr><td>Teen</td><td>10d</td><td>STP</td><td>SPL</td><td>TSC</td><td>20d</td><td>30d</td><td>45d</td><td>60d</td><td>Seva</td></tr>"+
		                "<tr><td>"+d.course_teen+"</td><td>"+d.course_10d+"</td><td>"+d.course_stp+"</td><td>"+d.course_spl+"</td><td>"+d.course_tsc+"</td><td>"+d.course_20d+"</td><td>"+d.course_30d+"</td><td>"+d.course_45d+"</td><td>"+d.course_60d+"</td><td>"+d.course_seva+"</td></tr></table></td>"+
		                "<td><label>Details:</label>"+
		                "<br>First: "+d.first_course+", Last: "+d.last_course+"</td>"+
		                "<td><label>Practice Details:</label>"+ 
		                "<br>"+d.practice_details+"</td>"+ photo +
		            "</tr>"+
		            "<tr>"+
		                "<td><label>Physical:</label>"+
		                "&nbsp;"+d.physical+"</td>"+			            			                			            	
		                "<td><label>Other Techniques:</label>"+
		                "<br>"+d.othertechnique+"</td>"+			            	
		                "<td><label>Dept:</label>"+
		                "<br>"+d.Dept+"</td>"+
		            "</tr>"+
		            "<tr>"+
		            	"<td><label>Mental:</label>"+
		                "&nbsp;"+d.mental+"</td>"+
 			            "<td><label>Medication:</label>"+
		                "<br>"+d.medication+"</td>"+			            	
 			            "<td><label>Intoxicants:</label>"+
		                "<br>"+d.addiction+"</td>" + left_reason + 
		            "</tr>"+
		            "<tr>"+
			            "<td><label>Internal Note:</label>"+
			            "&nbsp;"+d.note+"</td>"+
	 				    "<td><label>Other Info:</label>"+
	 				    "&nbsp;"+d.extra+"</td>"+
	 				    "<td><label>Willing-to-Serve:</label>"+
	 				    "<br>"+d.willingtoserve+"</td>"+ 
			            "<td><label>Discourse-Lang:</label>"+
			            "<br>"+d.lang_discourse +"</td>" + "<td>" + pregnant + "</td>" +
 		            "</tr>"+
                "<tr>"+
                  "<td><label>Friend-Family:</label>"+
                  "&nbsp;"+d.friend_family+"</td>"+
                "</tr>"+
 		            "<tr>"+
		            "<td colspan=6><div class=\"applied-courses-"+d.aid+"\">Loading Course Data...</div></td>"+
		            "</tr>"+
		            "<tr>"+
		            "<td colspan=6><div class=\"internal-reviews-"+d.aid+"\">Loading Internal Review Comments...</div></td>"+
		            "</tr>"+
		            "<tr>"+
		            "<td colspan=6><div class=\"activity-log-"+d.aid+"\">Loading Activity Log...</div></td>"+
		            "</tr>"+
		        "</table>"+
		    "</div>";
		}

		(function ($) {
			$(document).ready(function(){

				var dataset = '.$data.';
				var letters = '.$letters_json.';				
				var lettersCentre = '.(int) $centre.';
				var dhUserName = '.drupal_json_encode($user->name).';
				/* A long-course review decision (Approved / Rejected on an R-ATReview or A-ATReview row) is the centre team
				   deciding for the teacher: ask for the comment saved with that step (optional when approving, the reason
				   when rejecting). The server puts who decided for whom in front of it (dh_lc_review_comment).
				   The box opens when the decision is chosen (atSelect: it only keeps the comment, Update saves) and again at
				   Update if it was cancelled. A decision needs the teacher of that step chosen (Recommending AT / Area AT), and
				   approving the Recommending step also the Area teacher (the server checks the same). */
				function dhLcIsReviewDecision(rd, s)
				{
					return (["Approved", "Rejected-R-AT", "Rejected-A-AT"].indexOf(s) >= 0 && ["R-ATReview", "A-ATReview"].indexOf(rd.app_status) >= 0)
						|| (s == "SendBack-R-AT" && rd.app_status == "A-ATReview");
				}
				function dhLcMissingTeacherMsg(rd, s)
				{
					var reco = $.trim(rd.reco_t || ""), area = $.trim(rd.area_t || "");
					if (rd.app_status == "R-ATReview" && !reco)
						return "Choose the Recommending AT first: edit the application.";
					if (rd.app_status == "A-ATReview" && !area)
						return "Choose the Area teacher first: edit the application.";
					if (s == "Approved" && rd.app_status == "R-ATReview" && !area)
						return "Choose the Area teacher first: edit the application, then approve.";
					return "";
				}
				function dhLcReviewComment(rd, s, send, atSelect)
				{
					var reco = (rd.app_status == "R-ATReview");
					var at = $.trim((reco ? rd.reco_t : rd.area_t) || "");
					var step = reco ? "Recommending AT" : "Area AT";
					var reject = (s != "Approved");
					var esc = function (t) { return $("<div/>").text(t).html(); };
					var who = at ? "&quot;" + esc(at) + "&quot;" : "the teacher";
					/* Send back to the Recommending AT (12 Dec 2026): the reason is needed; the Recommending AT sees it, the
					   student does not (the student is only told the application is with the Recommending AT again). */
					if (s == "SendBack-R-AT")
					{
						$.confirm({
							title: "Send back to the Recommending AT",
							content: "<form class=\"formName\"><div class=\"form-group\">"
								+ "<label>Why is it sent back? (needed)</label>"
								+ "<textarea class=\"form-control lc-review-comment\" rows=\"3\"></textarea>"
								+ "<p style=\"margin:6px 0 0;color:#555;font-size:12px\">The Recommending AT " + esc($.trim(rd.reco_t || "")) + " sees this; the student does not. "
								+ "It starts with: <i>Sent back by user &quot;" + esc(dhUserName) + "&quot; on behalf of Area AT " + who + ":</i></p>"
								+ (atSelect ? "<p style=\"margin:6px 0 0;font-weight:bold\">Then press Update to send it back.</p>" : "") + "</div></form>",
							buttons: {
								ok: { text: atSelect ? "OK" : "Send back", btnClass: "btn-blue", action: function () {
									var c = $.trim(this.$content.find(".lc-review-comment").val());
									if (!c) { $.alert("Please write why it is sent back."); return false; }
									send(c);
								}},
								cancel: function () {}
							}
						});
						return;
					}
					$.confirm({
						title: (reject ? "Reject" : "Approve") + " the " + step + " review",
						content: "<form class=\"formName\"><div class=\"form-group\">"
							+ "<label>" + (reject ? "Rejection reason (needed)" : "Comment (optional)") + "</label>"
							+ "<textarea class=\"form-control lc-review-comment\" rows=\"3\"></textarea>"
							+ "<p style=\"margin:6px 0 0;color:#555;font-size:12px\">Saved as the " + step + " comment. Unless you are "
							+ (at ? esc(at) : "that teacher") + ", it starts with: <i>" + (reject ? "Rejected" : "Approved") + " by user &quot;"
							+ esc(dhUserName) + "&quot; on behalf of " + who + " with comment:</i></p>"
							+ (atSelect ? "<p style=\"margin:6px 0 0;font-weight:bold\">Then press Update to save the decision.</p>" : "") + "</div></form>",
						buttons: {
							ok: { text: atSelect ? "OK" : (reject ? "Reject" : "Approve"), btnClass: reject ? "btn-red" : "btn-green", action: function () {
								var c = $.trim(this.$content.find(".lc-review-comment").val());
								if (reject && !c) { $.alert("Please give the rejection reason."); return false; }
								send(c);
							}},
							cancel: function () {}
						}
					});
				}
				var courseTypeNames = '.(json_encode(db_query("select td_id, td_val1 from dh_type_detail where td_type = 'COURSE-TYPE'")->fetchAllKeyed(), JSON_HEX_TAG | JSON_HEX_AMP | JSON_HEX_APOS | JSON_HEX_QUOT) ?: '{}').';
				var courses = '.$courses_json.';
				var centres = '.$centres_json.';
				var centresAdd = '.$centres_add_json.';
				var xferToken = '.$xfer_token_json.';


			    var buttonCommon = {
			        exportOptions: {
			            format: {
			            	header: function( data, column, node ) {
			            		var h = ["Name", "Gender", "Age", "Courses", "PhoneMobile", "PhoneHome", "PhoneOffice", "Email", "Education", "Occupation", "Company", "Designation/Dept", "Address", "Pin", "City", "State","Country", "Accommodation","ID Type", "ID No", "Conf No", "Physical Health", "Mental Health", "Medication", "Pregnancy Details", "Other Meditation Techniques", "Emergency Name", "Emergency Relation", "Emergency Contact No", "Language", "Addiction", "Other Info", "Friend Family", "ID Issued Date", "ID Issued By", "DOB", "Nationality", "Status", "CreatedDate", "Old/New", "Student/Server"];
			            		return h[column];
			            	},
			                body: function ( data, row, column, node ) {
			                	var tmp = table.rows({search:"applied"}).data();
			                	var a;
			                	if ( column == 0 )
			                	{
			                		a = jQuery("<span>").html(tmp[ row ].name).text();
			                		a = a.replace("(PDF)", "").replace("(View)", "").replace(/\s+/g, " ").trim();
			                		return a;
			                	}
			                	else if ( column == 1 )
			                	{
			                		return tmp[ row ].gender; 
			                	}
			                	else if ( column == 2 )
			                	{
			                		return tmp[ row ].age; 
			                	}
			                	else if ( column == 3 )
			                	{
			                		a = "S: "+(+tmp[ row ].course_10d + +tmp[ row ].course_teen + +tmp[ row ].course_stp)+" L: "+(+tmp[ row ].course_20d + +tmp[ row ].course_30d + +tmp[ row ].course_45d + +tmp[ row ].course_60d + +tmp[ row ].course_spl + +tmp[ row ].course_tsc )+ " Seva: "+ tmp[ row ].course_seva; 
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
			                	else if (column == 17) {
			                		return tmp[ row ].section + " - " + tmp[ row ].acc; 
			                	}
			                	else if ( column == 18 )
			                	{
			                		return (tmp[ row ].passport?"Passport":"") + (tmp[ row ].voterid?"Voter ID":"") + (tmp[ row ].pancard?"Pan card":"") + (tmp[ row ].aadhar?"Aadhar":""); 
			                	}
			                	else if ( column == 19 )
			                	{
			                		return (tmp[ row ].passport?tmp[ row ].passport:"") + (tmp[ row ].voterid?tmp[ row ].voterid:"") + (tmp[ row ].pancard?tmp[ row ].pancard:"") + (tmp[ row ].aadhar?tmp[ row ].aadhar:""); 
			                	}
			                	else if ( column == 20 )
			                	{
			                		return tmp[ row ].confno; 
			                	}
			                	else if ( column == 21 )
			                	{
			                		return tmp[ row ].physical; 
			                	}
			                	else if ( column == 22 )
			                	{
			                		return tmp[ row ].mental; 
			                	}
			                	else if ( column == 23 )
			                	{
			                		return tmp[ row ].medication; 
			                	}
			                	else if ( column == 24 )
			                	{
			                		return tmp[ row ].pregnant; 
			                	}
			                	else if ( column == 25 )
			                	{
			                		return tmp[ row ].othertechnique; 
			                	}
			                	else if ( column == 26 )
			                	{
			                		return tmp[ row ].emergency_name; 
			                	}
			                	else if ( column == 27 )
			                	{
			                		return tmp[ row ].emergency_relation; 
			                	}
			                	else if ( column == 28 )
			                	{
			                		return tmp[ row ].emergency_num; 
			                	}
			                	else if ( column == 29 )
			                	{
			                		return tmp[ row ].lang_discourse; 
			                	}
                        else if ( column == 30 )
                        {
                          return tmp[ row ].addiction;
                        }
                        else if ( column == 31 )
                        {
                          return tmp[ row ].extra;
                        }
                        else if ( column == 32 )
                        {
                          return tmp[ row ].friend_family;
                        }
                        else if ( column == 33 )
                        {
                          return tmp[ row ].id_issued_date;
                        }
                        else if ( column == 34 )
                        {
                          return tmp[ row ].id_issued_by;
                        }
                        else if ( column == 35 )
                        {
                          return tmp[ row ].dob;
                        }
                        else if ( column == 36 )
                        {
                          return tmp[ row ].nationality;
                        }
                        else if ( column == 37 )
                        {
                          return tmp[ row ].app_status;
                        }
                        else if ( column == 38 )
                        {
                          return tmp[ row ].app_created;
                        }
                        else if ( column == 39 )
                        {
                          return tmp[ row ].old_new;
                        }
                        else if ( column == 40 )
                        {
                          return tmp[ row ].sit_serve;
                        }

			                	
		
			                	return data;
			                }
			            }
			        }
			    };


			    var iOS = !!navigator.platform && /iPad|iPhone|iPod/.test(navigator.platform);

				var table = $("#table-applicants").DataTable({
					dom: "'.$page_dom.'",  /*lBfr<\"clear\"p>tip*/
					data: dataset,
					"columnDefs": [
					            {
					                "targets": [ 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31, 32, 33, 34, 35, 36, 37, 38, 39, 40],
					                "visible": false,
					                "searchable": false
					            },
					            {
					                "targets": [ 3, 4 ],
					                "visible": false,
					                "searchable": true
					            },
			        ],					
			        columns: [
			            {
			                "class":          "details-control",
			                "orderable":      false,
			                "data":           null,
			                "title":		  "Detail",
			                "defaultContent": ""
			            },				        
			            { data: "name", "title" : "Applicant Name" },
			            { data: "eocd", "title" : "Edu/Occ/Comp/Desig" },
			            /* Shown as +91 98765 43210; the table search also finds the number as stored (9876543210). */
			            { data: "contact_mobile", "title" : "Mobile", render: function(data, type, row) { return type === "filter" ? data + " " + row.contact_mobile_raw : data; } },
			            { data: "contact_email", "title" : "Email" },
			            { data: "status", "title" : "Status" },
			            { data: "o_n", "title" : "Type" },
				        { data: "age", "title" : "Age"},
				        { data: null, "title" : "ChangeStatus", render: function(data, type, row) {
				        	'.$status_action.'	
				        } },
				        { data: null, "title" : "Action", render: function(data, type, row) {
				        		var a = "'.$action.'";
				        		var str = "";
				        		if (a != "")
				        		{
					        		var t = a.split(",");
					        		str += "<select id=\"action-type\" class=\"action-select\"><option value=\"\" selected=\"selected\">Choose</option>";
					        		for (var i=0; i < t.length; i++ )
					        		{
					        			if ( t[i] == "Transfer" || t[i] == "Delete" )
					        			{
						        			if ((data.allowtransfer == 1)   )
						        			{
						        				str += "<option value=\""+t[i]+"\">"+t[i]+"</option>";
						        			}
					        			}
					        			else if ( t[i] == "Certificate" )
					        			{
					        				if (data.cert == 1)
					        					str += "<option value=\"Certificate\">Certificate</option>";
					        			}
					        			else
					        				str += "<option value=\""+t[i]+"\">"+t[i]+"</option>";
					        		}
					        		str += "</select>";
					        	}
				        		if ( '.$can_add_review.' )
				        			str += "<div style=\"margin-top:6px\"><a href=\"#\" class=\"add-review-btn\" style=\"display:inline-block;padding:2px 10px;background:#2e7d32;color:#fff;border-radius:12px;text-decoration:none;font-size:12px;white-space:nowrap;\">+ Add Review Comment</a></div>";
				        		if (str == "")
				        			return "No Access";
				        		return str;
				        } },
				        { data: null, "title": "" },
				        { data: null, "title": "" },
				        { data: null, "title": "" },
				        { data: null, "title": "" },
				        { data: null, "title": "" },
				        { data: null, "title": "" },
				        { data: null, "title": "" },
				        { data: null, "title": "" },
				        { data: null, "title": "" },
				        { data: null, "title": "" },
				        { data: null, "title": "" },
				        { data: null, "title": "" },
				        { data: null, "title": "" },
				        { data: null, "title": "" },
				        { data: null, "title": "" },
				        { data: null, "title": "" },
				        { data: null, "title": "" },
				        { data: null, "title": "" },
				        { data: null, "title": "" },
				        { data: null, "title": "" },
                { data: null, "title": "" },
                { data: null, "title": "" },
                { data: null, "title": "" },
                { data: null, "title": "" },
                { data: null, "title": "" },
                { data: null, "title": "" },
                { data: null, "title": "" },
                { data: null, "title": "" },
                { data: null, "title": "" },
                { data: null, "title": "" },
                { data: null, "title": "" },
		            ],
		            "fnRowCallback": function (nrow, data, display_index) {
		            	if (parseInt(data.referral) > 0 )
		            	{
 					   		$(nrow).addClass("referral");
		            	}
					},
					"drawCallback": function (settings) {
						var api = this.api();
						var $tb = $("#table-applicants tbody");
						$tb.find("tr.tag-strip").remove();
						$tb.find("tr").removeClass("has-tag-strip unit-a unit-b");
						var colspan = $("#table-applicants thead th").filter(":visible").length || 8;
						var n = 0;
						api.rows({ page: "current" }).every(function () {
							var d = this.data();
							var $node = $(this.node());
							// Zebra per applicant-unit (row + its tag strip share one shade)
							// so they read as a single block, not two striped rows.
							var u = (n % 2 === 0) ? "unit-a" : "unit-b";
							$node.addClass(u).attr("data-urow", d.aid);
							if (d && d.tag_block) {
								$node.addClass("has-tag-strip");
								var refc = $node.hasClass("referral") ? " referral" : "";
								// Two empty leading cells align with Detail + Name so the tags
								// begin under the Edu/Occ/Comp/Desig column and run to the row end.
								var span = Math.max(1, colspan - 2);
								$("<tr class=\"tag-strip " + u + refc + "\" data-urow=\"" + d.aid + "\"><td class=\"tag-strip-pad\"></td><td class=\"tag-strip-pad\"></td><td colspan=\"" + span + "\">" + d.tag_block + "</td></tr>").insertAfter($node);
							}
							n++;
						});
						// Age groups of the rows the search box and filters leave (never throws).
						if (window.dhAgeGroups) { window.dhAgeGroups.update(api); }
					},
                  	/*buttons: ["copy","csv","excel","pdf","print"], */ 
					buttons:   [  
						'.$button_access.'                        
			         ]                  	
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
		            var $strip = tr.nextAll(".tag-strip").first();
		            if ($strip.length) { tr.after($strip); }
			 
			            $("div.slider", row.child()).slideDown();
		            	$(".clarification-response-"+row.data().aid).load("/app-clarifications/"+row.data().aid);
		            	$(".applied-courses-"+row.data().aid).load("/app-courses/"+row.data().aid);
		            	$(".activity-log-"+row.data().aid).load("/app-activity/"+row.data().aid);
		            	$(".internal-reviews-"+row.data().aid).load("/applicant-reviews/"+row.data().aid);
			        }
			    });

				// Hover the whole applicant-unit (row + its tag strip) together.
				$("#table-applicants tbody").on("mouseenter", "tr[data-urow]", function () {
					$("#table-applicants tbody tr[data-urow=\"" + $(this).attr("data-urow") + "\"]").addClass("unit-hover");
				}).on("mouseleave", "tr[data-urow]", function () {
					$("#table-applicants tbody tr[data-urow=\"" + $(this).attr("data-urow") + "\"]").removeClass("unit-hover");
				});

				$("#table-applicants tbody").on("change", ".status-select", function() {
					var s = $(this);
					//alert($(this).val());
					var tmp = $(this).val();
			        var tr = s.closest("tr");
			        var row = table.row( tr );
	                $(".sub-letter-"+row.data().aid).text("");
	                $(".sub-letter-"+row.data().aid).attr("subletter", "");
	                $(".sub-letter-"+row.data().aid).attr("subcomment", "");
	                $(".sub-letter-"+row.data().aid).attr("subreview", "").attr("reviewready", "");
					// A long-course review decision: its comment box now (dhLcReviewComment); no letter choice for it.
					if (dhLcIsReviewDecision(row.data(), tmp))
					{
						var rdr = row.data();
						var missr = dhLcMissingTeacherMsg(rdr, tmp);
						if (missr)
						{
							$.alert(missr);
							s.val("");
							return;
						}
						dhLcReviewComment(rdr, tmp, function (c) {
							$(".sub-letter-"+rdr.aid).attr("subreview", c).attr("reviewready", "1").text(c ? "Comment: " + c : "No comment");
						}, true);
						return;
					}
					// No letter for this status and course type: say so under the status (js/search-letter-note.js).
					// Not for rows of another centre, rows transferred after the page loaded, or long-course review rows.
					var rd = row.data();
					var lnote = "";
					if (window.dhLetterNote && rd.centreid == lettersCentre && !rd.transferred
						&& ["R-ATReview", "A-ATReview", "R-ATTransfer"].indexOf(rd.app_status) < 0)
					{
						lnote = window.dhLetterNote.note(letters, tmp, rd.coursetype, courseTypeNames[rd.coursetype]);
						if (lnote)
							$(".sub-letter-"+rd.aid).append($("<span class=\"letter-none\" style=\"color:#c62828;font-weight:bold\"></span>").text(lnote));
					}
					// Custom, but this centre has no Custom letter for the course type (the automatic LC letters are not
					// offered, inc/letter-protect.inc): nothing could be sent, so say so instead of updating with no letter.
					if (tmp == "'.$system_statues['STATUS-CUSTOM'].'" && rd.centreid == lettersCentre && !rd.transferred)
					{
						var cct = rd.coursetype, clist = letters[tmp] || [];
						var cavail = (typeof cct === "undefined") ? clist : clist.filter(function (x) { return x.type == 0 || x.type == cct; });
						if (!cavail.length)
						{
							$.alert("There is no Custom letter for this course type. Add one on the Letters page first.");
							s.val("");
							return;
						}
					}
					if ( (letters[tmp] === null) || (typeof letters[tmp] !== "object") )
						return;
					// Offer only letters for this row course type or for all types (0), the same
					// rule dh_send_letter() uses when no letter is picked. No course type on the
					// row: fall back to the full list, as before.
					var ct = row.data().coursetype;
					var avail = (typeof ct === "undefined") ? letters[tmp] : letters[tmp].filter(function (x) { return x.type == 0 || x.type == ct; });
					// Only one letter applies: show its name below the status so the user can see
					// which letter Update will send. The id is not set: the server picks the same
					// letter from the applicant centre. Skipped when the letter list is not for this
					// row (multi-centre LC search) or the row was transferred after page load.
					if ( avail.length == 1 && row.data().centreid == lettersCentre && !row.data().transferred && !lnote )
						$(".sub-letter-"+row.data().aid).text(avail[0].status);
					if ( avail.length > 1 )
					{
						$.confirm({
						    title: row.data().name,
						    content: "" +
						    "<form action=\"\" class=\"formName\">" +
						    "<div class=\"form-group\">" +
						    "<label>Select Letter to send</label>" +
						    "<select class=\"letter-select form-control\" name=\"letter_select\" required><option value=\"\">Choose</option></select>" +
						    "<label>Additional Comment to send</label>"+
						    "<textarea name=\"comment\" id=\"txt-comment\"></textarea>"+
						    "</div>" +
						    "</form>",
						    buttons: {
						        formSubmit: {
						            text: "Select",
						            btnClass: "btn-blue",
						            action: function () {
						                var letter = this.$content.find(".letter-select").val();
						                var letter_txt = this.$content.find(".letter-select :selected").text();
						                var comment = this.$content.find("#txt-comment").val();
						                if(!letter){
						                    $.alert("Please select a letter");
						                    return false;
						                }
								        var tr = s.closest("tr");
								        var row = table.row( tr );

						                $(".sub-letter-"+row.data().aid).text(letter_txt);
						                $(".sub-letter-"+row.data().aid).attr("subletter", letter);
						                // Keep the comment with its own row (it used to be one page-wide value,
						                // so it could go out with another row or another letter).
						                $(".sub-letter-"+row.data().aid).attr("subcomment", comment);
						                //$.alert("Your selected " + letter);
						            }
						        },
						        cancel: function () {
						            //close
						        },
						    },
						    onContentReady: function () {
						        // bind to events
						        var jc = this;
						        $(".letter-select").empty();
						        var i = 0;
						        for(l = avail.length; i < l; i++)
						        {
						        	$(".letter-select").append($("<option>", { value : avail[i].id }).text( avail[i].status ));
						        }
						        this.$content.find("form").on("submit", function (e) {
						            // if the user submits the form by pressing enter in the field.
						            e.preventDefault();
						            jc.$$formSubmit.trigger("click"); // reference the button and click it
						        });
						    }
						});
					}

					//alert(letters[tmp].length);
				});

				$("#table-applicants tbody").on("click", ".update-status", function() {
					var id = $(this).attr("id").replace("btn-", "");
					var s = $("#new-status-"+id).val() ;
					var letter = $(".sub-letter-"+id).attr("subletter");
					var comment = $(".sub-letter-"+id).attr("subcomment") || "";
					if (s == "")
					{
						alert("Please select a status");
						return;
					}
					var tr1 = $(this).closest("tr");
					var row1 = table.row( tr1 );
					// Custom with the letter list closed without a choice: ask for the letter, never send one nobody picked.
					// (When only one letter fits, its name is already shown under the status and the server sends that one.)
					var rdc = row1.data() || {};
					if (s == "'.$system_statues['STATUS-CUSTOM'].'" && !letter && !$(".sub-letter-"+id).text() && rdc.centreid == lettersCentre && !rdc.transferred)
					{
						alert("Please choose the letter to send: select Custom again and pick a letter.");
						return;
					}
					// The AT transferred this application and is still its recommending AT: ask before sending it back to them.
					var tat = (row1.data() || {}).transfer_at;
					if (s == "R-ATReview" && tat)
					{
						if (!confirm(tat + " transferred this application to the registrar.\nSend it back to " + tat + "?\n\nTo choose another AT, click Cancel and edit the application first."))
							return;
					}

					var send = function (comment) {
					$(tr1).loading();
					$.getJSON( "/change-status/"+id, { s: s, l: letter, c:comment } )
					  .done(function( json ) {
					  	if (json.status == "OK")
					  	{
					  		$(".sub-letter-"+id).attr("subcomment", "").attr("subreview", "").attr("reviewready", "");
					  		if ( s != "'.$system_statues['STATUS-CUSTOM'].'")
								row1.data().status = s;
							if ( json.newstatus != "" )
								row1.data().status = json.newstatus;
							if ( json.confno != "" )
								row1.data().status = s + " ("+json.confno+")";
							//row1.data().confno = json.confno;
							var d = row1.data().status;
							row1.invalidate().draw("page");
							tr1.children("td").css("background-color", "#bdcdea");						  		
					  	}
					  	else
					  		alert("Update failed!\n"+json.msg)
					  	$(tr1).loading("stop");
					  })
					  .fail(function( jqxhr, textStatus, error ) {
					    alert(dhAjaxFailMsg("The status update", jqxhr, textStatus));
					    $(tr1).loading("stop");
					});
					};
					var rd1 = row1.data() || {};
					if (dhLcIsReviewDecision(rd1, s))
					{
						var sl1 = $(".sub-letter-"+id);
						var miss1 = dhLcMissingTeacherMsg(rd1, s);
						if (miss1)
							$.alert(miss1);
						else if (sl1.attr("reviewready") == "1")
							send(sl1.attr("subreview") || "");
						else
							dhLcReviewComment(rd1, s, send, false);
					}
					else
						send(comment);

				});

				//$("#table-applicants tbody").on("click", ".applicant-del", function() {
				function app_del( s )
				{
			        var tr = $(s).closest("tr");
			        var row = table.row( tr );
			        var id = row.data().aid;
					var r = confirm("Are you sure you want to delete applicant "+$("<div/>").html(row.data().name).text()+" ?");
					if (r == true)
					{
       					$(tr).loading();
						$.getJSON( "/app/"+id+"/delete", {} )
						  .done(function( json ) {
						  	if (json.status == "OK")
						  	{
						  		//row.delete();
								tr.children("td").css("background-color", "#ff0000");						  		
						  	}
						  	else
						  		alert("Update failed "+json.msg);
						  	$(tr).loading("stop");
						  	//row.remove();
						  })
						  .fail(function( jqxhr, textStatus, error ) {
						    alert(dhAjaxFailMsg("The delete", jqxhr, textStatus));
						    $(tr).loading("stop");
						});
					}

				}

                function app_at_email( s )
                {
                    var tr = $(s).closest("tr");
                    var row = table.row( tr );
                    var id = row.data().aid;
                    var r = true;
                    if (r == true)
                    {
                        $(tr).loading();
                        $.getJSON( "/app/"+id+"/send-at-email", {} )
                          .done(function( json ) {
                                alert(json.msg);
                          })
                          .fail(function( jqxhr, textStatus, error ) {
                            alert(dhAjaxFailMsg("Sending the LC review email", jqxhr, textStatus));
                            $(tr).loading("stop");
                        });
                        $(tr).loading("stop");
                    }

                }

				function add_review( s )
				{
					var tr = $(s).closest("tr");
					var row = table.row( tr );
					var id = row.data().aid;
					var nm = row.data().name;
					var edId = "review-editor-" + id;
					$.confirm({
						title: "Add Internal Review Comment",
						columnClass: "large",
						content: "<div style=\"margin-bottom:8px\"><b>" + nm + "</b></div><form class=\"formName\"><textarea id=\"" + edId + "\" name=\"review\" rows=\"10\" style=\"width:100%\"></textarea></form>",
						onContentReady: function () {
							if (window.CKEDITOR) {
								if (CKEDITOR.instances[edId]) { CKEDITOR.instances[edId].destroy(true); }
								var cfg = { removePlugins: "elementspath", resize_enabled: false };
								var w = window.innerWidth || document.documentElement.clientWidth || 0;
								if (w > 0 && w <= 768) {
									/* minimal toolbar on phones/small tablets */
									cfg.toolbar = [
										{ name: "basicstyles", items: ["Bold","Italic","Underline"] },
										{ name: "paragraph", items: ["NumberedList","BulletedList"] },
										{ name: "colors", items: ["TextColor"] },
										{ name: "cleanup", items: ["RemoveFormat"] }
									];
								} else {
									/* curated (not full) toolbar on desktop */
									cfg.toolbar = [
										{ name: "basicstyles", items: ["Bold","Italic","Underline","Strike"] },
										{ name: "colors", items: ["TextColor","BGColor"] },
										{ name: "paragraph", items: ["NumberedList","BulletedList","Blockquote","JustifyLeft","JustifyCenter","JustifyRight"] },
										{ name: "links", items: ["Link","Unlink"] },
										{ name: "clipboard", items: ["Undo","Redo"] },
										{ name: "cleanup", items: ["RemoveFormat"] }
									];
								}
								/* Tighten paragraph spacing so Enter does not leave a big gap. */
								cfg.on = { instanceReady: function () { this.document.appendStyleText("p{margin:0 0 6px}ul,ol{margin:0 0 6px}"); } };
								CKEDITOR.replace(edId, cfg);
							}
						},
						onClose: function () {
							if (window.CKEDITOR && CKEDITOR.instances[edId]) { CKEDITOR.instances[edId].destroy(true); }
						},
						buttons: {
							save: {
								text: "Save Review",
								btnClass: "btn-blue",
								action: function () {
									var html = (window.CKEDITOR && CKEDITOR.instances[edId]) ? CKEDITOR.instances[edId].getData() : $("#" + edId).val();
									if ( $.trim(html.replace(/<[^>]*>/g, "")) == "" ) { $.alert("Please enter a review note."); return false; }
									$.post( "/add-review/" + id, { r: html }, function (json) {
										if (json && json.status) {
											$.alert("Review added.");
											if ( row.child && row.child.isShown() ) {
												$(".internal-reviews-" + id).load("/applicant-reviews/" + id);
											}
										} else {
											$.alert((json && json.msg) ? json.msg : "Failed to add review.");
										}
									}, "json").fail(function () { $.alert("Failed to add review."); });
								}
							},
							cancel: { text: "Cancel" }
						}
					});
				}

				function add_referral( s )
				{
			        var tr = $(s).closest("tr");
			        var row = table.row( tr );
			        var id = row.data().aid;
					
					window.location.href = "'.$referral_add_url.'?aid="+id;					
				}
				function add_center_referral( s )
				{
			        var tr = $(s).closest("tr");
			        var row = table.row( tr );
			        var id = row.data().aid;
					
					window.location.href = "/center-referral/'.arg(1).'/add?aid="+id;					
				}

				$(document).on("change", "#centre-select", function(){
					// Empty the course list at once, so a course of the centre picked before cannot be chosen meanwhile.
					var $cs0 = $(".course-select");
					if ($cs0.hasClass("select2-hidden-accessible")) $cs0.select2("destroy");
					$cs0.empty().append($("<option>", { value : "" }).text("Loading..."));
					$cs0.select2({ width: "100%" });
					$.getJSON( "/get-courses/"+$(this).val(), {} )
					  .done(function( courses ) {
					        var $cs = $(".course-select");
					        if ($cs.hasClass("select2-hidden-accessible")) $cs.select2("destroy");
					        $cs.empty();
					        var i = 0;
					        for(l = courses.length; i < l; i++)
					        {
					        	$cs.append($("<option>", { value : courses[i].id }).text( courses[i].name ));
					        }
					        $cs.select2({ width: "100%" });

					  })
					  .fail(function( jqxhr, textStatus, error ) {
					    var err = textStatus + ", " + error;
					    var $cs = $(".course-select");
					    if ($cs.hasClass("select2-hidden-accessible")) $cs.select2("destroy");
					    $cs.empty();
					    $cs.select2({ width: "100%" });
					    alert("Error getting courses "+err);
					  });			
				});

				//$("#table-applicants tbody").on("click", ".course-transfer,.applicant-add", function() {
				$("#table-applicants tbody").on("click", ".add-review-btn", function(e) {
					e.preventDefault();
					add_review($(this));
				});

				$("#table-applicants tbody").on("change", "#action-type", function() {
					var s = $(this);
					//var action = s.attr("action");
					var action = $(this).val();					
			        var tr = $(this).closest("tr");
			        var row = table.row( tr );
			        var centre_id = row.data().centreid;
			        console.log(action);
			        if ( action == "" )
			        	return;
			        if (action == "Add Referral")
			        {
			        	add_referral(s);
			        	return;
			        }
			        if (action == "Add Center Referral")
			        {
			        	add_center_referral(s);
			        	return;
			        }
			        if ( action == "Delete" )
			        {
			        	app_del(s);
			        	return;
			        }
                    if ( action == "Send LC Review Email" )
                    {
                        app_at_email(s);
                        return;
                    }
			        if ( action == "Certificate" )
			        {
			        	window.open("/certificate/" + row.data().aid, "_blank");
			        	s.val("");
			        	return;
			        }
			        var comment_transfer = "";
			        if ( action == "Transfer")
			        	comment_transfer = "<label>Comment</label><br><textarea name=\"comment\" id=\"trf-comment\" size=\"30\"></textarea>";
					$.confirm({
					    title: "",
					    content: "" +
					    "<form action=\"\" class=\"formName\">" +
					    "<div class=\"form-group\">" +
					    "<label>"+action+" "+row.data().name+" To Centre</label>" +
					    "<select class=\"centre-select form-control\" name=\"centre_select\" id=\"centre-select\" required><option value=\"\">Choose</option></select>" + "<label>To Course </label><select class=\"course-select form-control\" name=\"course_select\" required><option value=\"\">Choose</option></select>" +
					    comment_transfer +
					    "</div>" +
					    "</form>",
					    buttons: {
					        formSubmit: {
					            text: "Select",
					            btnClass: "btn-blue",
					            action: function () {
					                var course = this.$content.find(".course-select").val();
					                var course_txt = this.$content.find(".course-select :selected").text();
					            	var centre = this.$content.find(".centre-select").val();
					                var centre_txt = this.$content.find(".centre-select :selected").text();
					                var c = this.$content.find("#trf-comment").val();

					                if(!course){
					                    $.alert("Please select a course");
					                    return false;
					                }
							        var tr = s.closest("tr");
							        var row = table.row( tr );
		        					var id = row.data().aid;
		        					if ( course == row.data().courseid && action == "Transfer")
		        					{
		        						$.alert("Source and Destination course cannot be the same!");
		        						return false;	
		        					}
		        					$(tr).loading();
					                //$.alert("Your selected " + course + " - " + row.data().aid );
					                if ( action == "Transfer")
					                {
										// The save step checks the token; "Duplicate" = the person is already in that course: ask, then continue anyway (force).
										var doMove = function ( force ) {
										$.getJSON( "/move-to-course/"+id+"/"+course+"/"+centre, { c: c, t: xferToken, force: force } )
										  .done(function( json ) {
										  	if (json.status == "OK")
										  	{
												row.data().transferred = 1;
												tr.children("td").css("background-color", "#ffff00");
										  		$(tr).loading("stop");
										  	}
										  	else if (json.status == "Duplicate")
										  	{
										  		var who = "";
										  		for (var i = 0; i < json.matches.length; i++)
										  			who += "<li>" + $("<span>").text(json.matches[i].name + " (" + json.matches[i].status + ")").html() + "</li>";
										  		$.confirm({
										  			title: "Already in this course",
										  			content: "This person seems to have an application in that course already:<ul>" + who + "</ul>Transfer anyway?",
										  			buttons: {
										  				yes: { text: "Transfer anyway", btnClass: "btn-blue", action: function () { doMove(1); } },
										  				no: { text: "Cancel", action: function () { $(tr).loading("stop"); } }
										  			}
										  		});
										  	}
										  	else
										  	{
										  		alert("Update failed "+json.msg);
										  		$(tr).loading("stop");
										  	}
										  })
										  .fail(function( jqxhr, textStatus, error ) {
										    alert(dhAjaxFailMsg("The transfer", jqxhr, textStatus));
										    $(tr).loading("stop");
										});
										};
										doMove(0);
					                }
					                else
					                {
										location.href = "/app/add/"+centre+"/"+course+"?ref="+id;					                	
					                }
					            }
					        },
					        cancel: function () {
					            //close
					        },
					    },
					    onContentReady: function () {
					        // bind to event_set(event, fd, events, callback)
					        var jc = this;
					        $(".course-select").empty();
					        var i = 0;
					        for(l = courses.length; i < l; i++) 
					        {
					        	$(".course-select").append($("<option>", { value : courses[i].id }).text( courses[i].name ));
					        }
					        i = 0;
					        var centreList = (action == "Add" ? centresAdd : centres);   // Add: only centres this login can Add to
					        for(l = centreList.length; i < l; i++)
					        {
				     	 		$(".centre-select").append($("<option>", { value : centreList[i].id }).text( centreList[i].name ));
					     	}		
					        $(".centre-select").val(centre_id);
					        // Type-to-filter dropdowns. Attach to body (not the modal) so the
					        // list is not clipped by modal overflow; a high z-index (CSS) keeps
					        // it above jquery-confirm, and select2:open keeps the search box
					        // focusable inside the jquery-confirm focus trap.
					        this.$content.find(".centre-select, .course-select").select2({ width: "100%" });
					        $(document).off("select2:open.dhsel").on("select2:open.dhsel", function(){ var f = document.querySelector(".select2-container--open .select2-search__field"); if (f) f.focus(); });
					        this.$content.find("form").on("submit", function (e) {
					            // if the user submits the form by pressing enter in the field.
					            e.preventDefault();
					            jc.$$formSubmit.trigger("click"); // reference the button and click it
					        });
					    }
					});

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

function dh_manageapp_search_form($form, &$form_state, $edit_data = array())
{
	global $user;
	$centre_id = '';
	if (arg(1) <> '')
		$centre_id = arg(1);

  $admin_mode = (arg(0) == 'admin-bulk-mail') && user_access('admin mass mail');
  if ($admin_mode) {
    // Admin routes don't carry a centre in arg(1) (e.g. arg(1) is literally
    // "new" for admin-bulk-mail/new). Neutralize $centre_id to the existing
    // centre-0 sentinel (see dh_center c_id=0, the template/non-real centre)
    // so downstream single-centre queries (e.g. in dh_manageapp_search_results())
    // stay valid SQL and simply return nothing, instead of erroring out on a
    // bogus value like "c_center=new".
    $centre_id = 0;
  }
  // Admin "edit criteria" of an existing blast: admin-bulk-mail/{abm_id}/edit-criteria
  $abm_edit_id = ($admin_mode && arg(2) == 'edit-criteria') ? (int) arg(1) : 0;

  if (arg(0) == "bulk-mail" || $abm_edit_id)
  {
    $update_bm = 1;
    if (arg(0) == "bulk-mail") { $bm_id = arg(2); }
    if ( !empty($edit_data['status']) ) {
      $edit_data_status = explode( ', ', $edit_data['status'] );
      $edit_data['status'] = array_combine($edit_data_status, $edit_data_status);
    }
    else {
      $edit_data['status'] = array();
    }
    if ( !empty($edit_data['lang_discourse']) ) {
      $edit_data_ld = explode( ', ', $edit_data['lang_discourse'] );
      $edit_data['lang_discourse'] = array_combine($edit_data_ld, $edit_data_ld);
    }
    else {
      $edit_data['lang_discourse'] = array();
    }
    if ( !empty($edit_data['state']) ) {
      $edit_data_st = explode( ', ', $edit_data['state'] );
      $edit_data['state'] = array_combine($edit_data_st, $edit_data_st);
    }
    else {
      $edit_data['state'] = array();
    }
    if ( !empty($edit_data['country']) ) {
      $edit_data_c = explode( ', ', $edit_data['country'] );
      $edit_data['country'] = array_combine($edit_data_c, $edit_data_c);
    }
    else {
      $edit_data['country'] = array();
    }
    if ( !empty($edit_data['nationality']) ) {
      $edit_data_n = explode( ', ', $edit_data['nationality'] );
      $edit_data['nationality'] = array_combine($edit_data_n, $edit_data_n);
    }
    else {
      $edit_data['nationality'] = array();
    }
  }

	//$q = "select td_val1, td_val1 from dh_type_detail where td_key='Appl_stat' order by td_val1";
	$q = "select td_key, td_val1 from dh_type_detail where td_type='COURSE-SYSTEM-STATUS'";
	$system_statuses = db_query($q)->fetchAllKeyed();

  $q = "select td_key, td_key from dh_type_detail where td_type='COURSE-LC-STATUS'";
  $system_lc_statuses = db_query($q)->fetchAllKeyed();

	$q = "select td_key, td_key from dh_type_detail where td_type='COURSE-STATUS'";
	$statuses = db_query($q)->fetchAllKeyed();
//	$statuses[''] = '';

	$statuses[$system_statuses['STATUS-RECEIVED']] = $system_statuses['STATUS-RECEIVED'];
	$statuses[$system_statuses['STATUS-LEFT']] = $system_statuses['STATUS-LEFT'];
	$statuses[$system_statuses['STATUS-CONFIRMED']] = $system_statuses['STATUS-CONFIRMED'];
	$statuses[$system_statuses['STATUS-CANCELLED']] = $system_statuses['STATUS-CANCELLED'];
	$statuses[$system_statuses['STATUS-CLARIFICATIONRESPONSE']] = $system_statuses['STATUS-CLARIFICATIONRESPONSE'];
	$statuses[$system_statuses['STATUS-ATTENDED']] = $system_statuses['STATUS-ATTENDED'];
  $statuses[$system_statuses['STATUS-EXPECTED']] = $system_statuses['STATUS-EXPECTED'];
  $statuses[$system_statuses['STATUS-RECONFIRMATION']] = $system_statuses['STATUS-RECONFIRMATION'];
  $statuses[$system_lc_statuses['A-ATReview']] = $system_lc_statuses['A-ATReview'];
  $statuses[$system_lc_statuses['R-ATReview']] = $system_lc_statuses['R-ATReview'];
  $statuses[$system_lc_statuses['R-ATTransfer']] = $system_lc_statuses['R-ATTransfer'];
//	$statuses = db_query($q)->fetchAllKeyed();
//	$statuses[''] = 'Choose';

	if ( isset($form_state['storage']) )
	{
		$storage = $form_state['storage'];

        foreach ($storage as $key => $value) {
            if(is_string($value))
                $storage[$key] = addslashes($value);
        }

		if ($admin_mode) {
			$sel = (isset($storage['abm_centres']) && is_array($storage['abm_centres'])) ? array_filter($storage['abm_centres']) : array();
			if (!empty($sel)) {
				$where = "a_center in (" . implode(',', array_filter(array_map('intval', $sel))) . ")";
			}
			else {
				$where = "1=1"; // all centres
			}
		}
		else {
			if ($centre_id == '') { $centre_id = $storage['centre']; }
			$where = "a_center='" . $centre_id . "'";
		}
		if ( $storage['course'] <> '' )
			$where .= " and a_course='".$storage['course']."'";
		if ( $storage['f_name'] <> '' )
			$where .= " and a_f_name like '".trim($storage['f_name'])."%'";
		if ( $storage['l_name'] <> '' )
			$where .= " and a_l_name like '".trim($storage['l_name'])."%'";
		if ( $storage['conf_no'] <> '' )
		{
			$cn = trim($storage['conf_no']);
			// A certificate number (e.g. CAKKA/2026/0001) finds the student it was issued to.
			if (strpos($cn, '/') !== FALSE)
				$where .= " and a_id in (select cert_applicant from dh_certificate where cert_number = ".Database::getConnection()->quote(strtoupper($cn)).")";
			else
				$where .= " and a_conf_no = ".Database::getConnection()->quote($cn);
		}
		if ( $storage['phone_home'] <> '' )
			$where .= " and a_phone_home like '".trim($storage['phone_home'])."%'";
		if ( $storage['mobile'] <> '' )
			$where .= " and a_phone_mobile like '".trim($storage['mobile'])."%'";

		if ( isset($storage['status']) && count($storage['status']) > 0 )
		{
			if ( in_array( 'Attended',  $storage['status']) )
      {
        $where .= " and ( a_attended = '1' or  a_status in ( '".(implode("', '",$storage['status']))."' ) ) ";
      }
      else
      {
        $where .=  " and a_status in ('".(implode("', '",$storage['status']))."'".")";
      }
		}

		if ($storage['type'] <> 'Both')
			$where .= " and a_type = '".$storage['type']."'";

		if ( ! (user_access("access male") && (user_access("access female"))) )
		{
			if ( user_access("access male") ) $gender = 'M'; else $gender = 'F'; 
			$where .= " and a_gender ='$gender'";
		}
		elseif ( $storage['gender'] <> '' )
			$where .= " and a_gender = '".$storage['gender']."'";

		$multi_country = FALSE;
		if ( isset($storage['country']) && is_array($storage['country']) && count(array_filter($storage['country'])) > 0 )
		{
			$sel_countries = array_filter($storage['country']);
			$where .= " and a_country in ('".implode("', '", array_map('addslashes', $sel_countries))."')";
			$multi_country = count($sel_countries) > 1;
		}

		if ( isset($storage['lang_discourse']) && is_array($storage['lang_discourse']) && count(array_filter($storage['lang_discourse'])) > 0 )
		{
			$ld_list = implode("', '", array_map('addslashes', array_filter($storage['lang_discourse'])));
			if ( isset($storage['lang_discourse_op']) && $storage['lang_discourse_op'] === 'not_in' )
				$where .= " and (a_lang_discourse not in ('".$ld_list."') or a_lang_discourse is null or a_lang_discourse = '')";
			else
				$where .= " and a_lang_discourse in ('".$ld_list."')";
		}

		if ( !$admin_mode && $storage['is_foreign'] <> '' )
		{
			$centre_country = db_query("select c_country from dh_center where c_id=$centre_id")->fetchField();
			$where .= " and a_country NOT IN ('$centre_country')";
		}

		// State / City / Pin are country-specific: only applied when NOT multiple countries.
		if ( !$multi_country && isset($storage['state']) && is_array($storage['state']) && count(array_filter($storage['state'])) > 0 )
			$where .= " and s_name in ('".implode("', '", array_map('addslashes', array_filter($storage['state'])))."')";

		// Nationality (ae.ae_nationality) — independent of country, so no multi-country guard.
		if ( isset($storage['nationality']) && is_array($storage['nationality']) && count(array_filter($storage['nationality'])) > 0 )
			$where .= " and ae.ae_nationality in ('".implode("', '", array_map('addslashes', array_filter($storage['nationality'])))."')";

		if ( $storage['email'] <> '' )
			$where .= " and a_email LIKE '".$storage['email']."%'";

		if ( !$multi_country && isset($storage['pin']) && ($storage['pin'] <> '') )
    {
      $temp = explode("\r\n", $storage['pin']);
			$where .=  " and a_zip in ('".trim(implode("', '",$temp))."')";
    }

		if ( !$multi_country && isset($storage['city']) && ( $storage['city'] <> '') )
		{
			$temp = explode("\r\n", $storage['city']);
			$where .=  " and (ci.c_name in ('".trim(implode("', '",$temp))."'".") or a_city_str in ('".trim(implode("', '",$temp))."'".")) ";
		}
		if ( isset($storage['occupation']) && ( $storage['occupation'] <> '') )
		{
			$temp = explode("\r\n", $storage['occupation']);
			$where .=  " and a_occupation in ('".trim(implode("', '",$temp))."'".")";
		}
		if ( isset($storage['designation']) && ( $storage['designation'] <> '') )
		{
			$temp = explode("\r\n", $storage['designation']);
			$where .=  " and a_designation in ('".trim(implode("', '",$temp))."'".")";
		}
		if ( isset($storage['company']) && ( $storage['company'] <> '') )
		{
			$temp = explode("\r\n", $storage['company']);
			$where .=  " and a_company in ('".trim(implode("', '",$temp))."'".")";
		}
		if ( $storage['mode'] <> '' )
			$where .= " and a_source = '".$storage['mode']."'";
		if ( isset($storage['alist']) && ($storage['alist']) )
			$where .= " and a_alist=1";
		if ( isset($storage['is_at']) && ($storage['is_at']) )
			$where .= " and ac_teacher=1";
		if ( isset($storage['is_willing_to_serve']) && ($storage['is_willing_to_serve']) )
			$where .= " and a_willing_to_serve=1";
		if ( isset($storage['is_pregnant']) && ($storage['is_pregnant']) )
			$where .= " and ae_pregnant=1";
    // Least/Max number boxes: whole numbers only (inc/search.inc dh_search_count_where).
    $where .= dh_search_count_where($storage);


		$out = '<h2>'.l("Back to Search", "search-app/".$centre_id).'</h2>';
		//if ($storage['course'] <> '')
		//	$out .= "&nbsp;&nbsp;|&nbsp;&nbsp;".l("Add Applicant", "app/add/$centre_id/".$storage['course']);
		//$out .= '</h2>';
		$storage['db_type'] = 'a';
		if ( $storage['db_type'] == 'a' )
			$db_type = 'applicant';
		else
			$db_type = 'student';

    if ($admin_mode) {
      $centres_csv = '';
      if (isset($storage['abm_centres']) && is_array($storage['abm_centres'])) {
        $centres_csv = implode(',', array_filter(array_map('intval', $storage['abm_centres'])));
      }
      $abm_id = dh_admin_bulk_mail_create_draft($where, $storage, $centres_csv, $abm_edit_id);
      $cnt = (int) db_query("select abm_count from dh_admin_bulk_mail where abm_id=:id", array(':id' => $abm_id))->fetchField();
      $out = '<h2>' . l('Back to Admin Bulk Email', 'admin-bulk-mail') . '</h2>';
      $out .= '<p style="font-size:15px">This audience is <b>' . $cnt . '</b> recipient(s) (one email per unique address).</p>';
      $out .= '<p><a class="btn btn-primary" href="/admin-bulk-mail/' . $abm_id . '/compose">Compose bulk email for these ' . $cnt . ' recipients &raquo;</a></p>';
      // Read-only preview (first N) — no per-row action controls. The actual send
      // uses the stored criteria, not this table.
      $preview_limit = 25;
      $prows = array();
      foreach (dh_bulk_mail_preview_recipients($where, $preview_limit) as $r) {
        $parts = array();
        if (trim($r->a_address) !== '') { $parts[] = trim($r->a_address); }
        $citypin = trim(trim($r->city) . ' ' . trim($r->a_zip));
        if ($citypin !== '') { $parts[] = $citypin; }
        if (trim($r->state) !== '') { $parts[] = trim($r->state); }
        if (trim($r->country) !== '') { $parts[] = trim($r->country); }
        $address = implode(', ', $parts);
        $prows[] = array(check_plain($r->name), check_plain($address), check_plain($r->centre), check_plain($r->course));
      }
      $out .= '<h3>Preview' . ($cnt > 0 ? ' (showing ' . count($prows) . ' of ' . $cnt . ')' : '') . '</h3>';
      $out .= theme('table', array(
        'header' => array('Name', 'Address', 'Centre', 'Course'),
        'rows' => $prows,
        'empty' => 'No recipients match this criteria.',
      ));
      if ($cnt > count($prows)) {
        $out .= '<p><em>…and ' . ($cnt - count($prows)) . ' more. The full list is emailed when the blast is scheduled.</em></p>';
      }
      $form['out'] = array('#markup' => $out, '#weight' => 100);
      return $form;
    }

    if($storage['bulk-mail'])
    {
        $schedule_date = $storage['bulk-mail-schedule']['date'];
        if($storage['bm_id'])
        {
          dh_create_edit_bulk_mail_schedule($storage['bulk_mail_name'], $where, $storage['letters'], $schedule_date, $storage, $storage['bm_id']);
          drupal_set_message("Scheduled Bulk Email Updated.", 'status');
        }
        else
        {
          dh_create_edit_bulk_mail_schedule($storage['bulk_mail_name'], $where, $storage['letters'], $schedule_date, $storage);
          drupal_set_message("Scheduled Bulk Email.", 'status');
        }
        drupal_goto("centre/$centre_id/bulk-mail-schedule");
    }

    $out .= dh_manageapp_search_results( $db_type, $where, $centre_id );


		$form['out'] = array('#markup' => $out, '#weight' => 100 );
		return $form;
	}
	else
	{
		drupal_add_css(drupal_get_path('module', 'dh_manageapp').'/css/select2.min.css');
		drupal_add_css(drupal_get_path('module', 'dh_manageapp').'/css/manageapp.css');
		drupal_add_js(drupal_get_path('module', 'dh_manageapp').'/js/select2.min.js');


		if ( !$admin_mode && $centre_id == '' )
		{
			// Own centres: removed ones (uc_deleted) no longer count (inc/transfer-add.inc).
			if (user_access("access all centres"))
				$centres = db_query("select c_id, c_name from dh_center order by c_name")->fetchAllKeyed();
			else
				$centres = dh_xfer_own_centres($user->uid);
			if (count($centres) > 1)
				$centres[''] = 'Choose';			
			$form['centre'] = array('#title' => 'Centre', '#type' => 'select', '#options' => $centres, '#weight' => 1);
		}

		$max_old_courses =  date('Y-m-d',strtotime("-".variable_get('max_old_courses', '6 month')));
		$centre_append = '';
		if ( $centre_id <> '' )
			$centre_append = ' and c_center='.$centre_id.' ';
		$q = "select c_id, c_name from dh_course where c_start >= '$max_old_courses' $centre_append and c_deleted=0 order by c_start asc";
		$courses = $admin_mode ? array() : db_query($q)->fetchAllKeyed();
		$courses[''] = 'Choose';

		// Admin bulk email: a course can be picked only when exactly ONE centre is chosen,
		// from that centre's courses. Every centre's courses go to the page as data and the
		// page script fills the Course box (disabled for no centre or 2+ centres).
		$abm_courses_by_centre = array();
		$abm_one_centre = '';
		if ($admin_mode) {
			foreach (db_query("select c_id, c_name, c_center from dh_course where c_start >= :d and c_deleted=0 order by c_start asc", array(':d' => $max_old_courses)) as $cr) {
				$abm_courses_by_centre[$cr->c_center][] = array($cr->c_id, $cr->c_name);
			}
			$abm_sel = array();
			if (isset($form_state['storage']['abm_centres']) && is_array($form_state['storage']['abm_centres'])) { $abm_sel = $form_state['storage']['abm_centres']; }
			elseif ($update_bm && isset($edit_data['abm_centres']) && is_array($edit_data['abm_centres'])) { $abm_sel = $edit_data['abm_centres']; }
			$abm_sel = array_values(array_filter(array_map('intval', $abm_sel)));
			$abm_one_centre = (count($abm_sel) == 1) ? (string) $abm_sel[0] : '';
			if ($abm_one_centre !== '' && isset($abm_courses_by_centre[$abm_one_centre])) {
				foreach ($abm_courses_by_centre[$abm_one_centre] as $cr) { $courses[$cr[0]] = $cr[1]; }
			}
		}

		$q = "select c_code, c_name from dh_country order by c_name";
		$countries = db_query($q)->fetchAllKeyed();
		// Nationality values are stored on dh_applicant_extra.ae_nationality as the
		// nationality name (e.g. "Indian"), matching dh_country.c_nationality.
		$nationalities = db_query("select distinct c_nationality, c_nationality from dh_country where c_nationality is not null and c_nationality <> '' order by c_nationality")->fetchAllKeyed();
		// Country is a multi-select; no blank "Choose" option (select2 placeholder instead).
		// States grouped by country code, for the dependent State dropdown (client-side cascade).
		$states_by_country = array();
		foreach (db_query("select s_country, s_name from dh_state order by s_name") as $srow) {
			$states_by_country[$srow->s_country][] = $srow->s_name;
		}

		$q = "select td_val1, td_val1 from dh_type_detail where td_key='APPLICATION-MODE' order by td_val1";
		$modes = db_query($q)->fetchAllKeyed();
		$modes[''] = 'Choose';

		$breadcrumb = '';
		if (arg(2) <> '')
			$breadcrumb .= l("Back to Course", "course/".$centre_id."/".arg(2));

		if ($centre_id <> '')
			$breadcrumb .= l("Back to Dashboard", "centre/".$centre_id);
		if ($breadcrumb <> '')
			$form['a'] = array('#markup' => '<h3>'.$breadcrumb.'</h3>');
		$form['#attributes'] = array('class' => array('container-inline'));
		if ($admin_mode) {
			$all_centres = db_query("select c_id, c_name from dh_center where c_id<>0 order by c_name")->fetchAllKeyed();
			$form['abm_centres'] = array(
				'#title' => 'Centres',
				'#type' => 'select',
				'#multiple' => 'multiple',
				'#options' => $all_centres,
				'#default_value' => ($update_bm && isset($edit_data['abm_centres']) && is_array($edit_data['abm_centres'])) ? $edit_data['abm_centres'] : array(),
				'#validated' => TRUE,
				'#weight' => 0,
				'#attributes' => array('id' => 'edit-abm-centres'),
				'#description' => 'Leave blank to target ALL centres.',
			);
		}
		$form['course'] = array('#title' => 'Course', '#type' => 'select','#default_value' => $update_bm?$edit_data['course']:'', '#options' => $courses, '#weight' => 1);
		if ($admin_mode) {
			// The page script changes the options, so the posted course is checked in
			// dh_manageapp_search_form_validate() instead of against #options.
			$form['course']['#validated'] = TRUE;
			$form['course']['#description'] = '<span class="abm-course-hint"' . ($abm_one_centre !== '' ? ' style="display:none"' : '') . '>Choose one centre to pick a course.</span>';
			$form['course']['#smart_description'] = FALSE;   // show the hint under the box, not as a tooltip
			if ($abm_one_centre === '') { $form['course']['#attributes'] = array('disabled' => 'disabled'); }
		}
		/*$form['db_type'] = array('#title' => 'DB Type', '#type' => 'radios', '#options' => array('s' => 'Student', 'a' => 'Applicant' ), '#default_value' => 'a',  '#weight' => 2);*/
		$form['f_name'] = array('#title' => 'First Name', '#type' => 'textfield', '#default_value' => $update_bm?$edit_data['f_name']:'', '#weight' => 3);
		$form['l_name'] = array('#title' => 'Last Name', '#type' => 'textfield', '#default_value' => $update_bm?$edit_data['l_name']:'', '#weight' => 4 );
		$form['conf_no'] = array('#title' => 'Confirmation / Certificate No', '#type' => 'textfield', '#default_value' => $update_bm?$edit_data['conf_no']:'', '#size' => 15, '#weight' => 5 );
		$form['status'] = array('#title' => 'Status', '#type' => 'select', '#default_value' => $update_bm?$edit_data['status']:'', '#options' => $statuses, '#multiple' => "multiple", '#weight' => 6, '#attributes' => array('id' => 'edit-app-status'));
		$form['type'] = array('#title' => 'Applicant Type', '#type' => 'radios', '#options' => array('Student' => 'Applicant', 'Sevak' => 'Sevak', 'Both' => 'Both'), '#default_value' => $update_bm?$edit_data['type']:'Both',  '#weight' => 7);
		$form['gender'] = array('#title' => 'Gender', '#type' => 'select', '#options' => array( '' => 'Choose', 'M' => 'Male', 'F' => 'Female'), '#default_value' => $update_bm?$edit_data['gender']:'',  '#weight' => 8);
		$form['country'] = array('#title' => 'Country', '#type' => 'select', '#multiple' => 'multiple', '#options' => $countries, '#default_value' => ($update_bm && isset($edit_data['country']) && is_array($edit_data['country'])) ? $edit_data['country'] : array(), '#validated' => TRUE, '#weight' => 9, '#attributes' => array('id' => 'edit-country'));
		//$form['state'] = array('#title' => 'State', '#type' => 'select', '#options' => $states, '#weight' => 4);
		// State is a dependent dropdown filled from the chosen Country (JS cascade).
		// #validated => TRUE so a JS-populated value is accepted on submit.
		$form['state'] = array('#title' => 'State', '#type' => 'select', '#multiple' => 'multiple', '#options' => array(), '#default_value' => ($update_bm && isset($edit_data['state']) && is_array($edit_data['state'])) ? $edit_data['state'] : array(), '#validated' => TRUE, '#weight' => 10, '#attributes' => array('id' => 'edit-state'));
		$form['nationality'] = array('#title' => 'Nationality', '#type' => 'select', '#multiple' => 'multiple', '#options' => $nationalities, '#default_value' => ($update_bm && isset($edit_data['nationality']) && is_array($edit_data['nationality'])) ? $edit_data['nationality'] : array(), '#validated' => TRUE, '#weight' => 10.5, '#attributes' => array('id' => 'edit-nationality'));
		$form['email'] = array('#title' => 'Email', '#type' => 'textfield', '#default_value' => $update_bm?$edit_data['email']:'', '#weight' => 11);
		$form['mode'] = array('#title' => 'Application Mode', '#type' => 'select', '#default_value' => $update_bm?$edit_data['mode']:'', '#options' => $modes, '#weight' => 18 );
		$langs = db_query("select l_name, l_name from dh_languages order by l_name")->fetchAllKeyed();
		$form['lang_discourse_op'] = array('#title' => 'Discourse Language', '#title_display' => 'invisible', '#type' => 'select', '#options' => array('in' => 'is any of', 'not_in' => 'is none of'), '#default_value' => ($update_bm && isset($edit_data['lang_discourse_op'])) ? $edit_data['lang_discourse_op'] : 'in', '#weight' => 19, '#prefix' => '<div class="lang-grp"><label class="control-label">Discourse Language</label><div class="lang-grp-row">');
		$form['lang_discourse'] = array('#title' => 'Discourse Language', '#title_display' => 'invisible', '#type' => 'select', '#multiple' => 'multiple', '#options' => $langs, '#default_value' => ($update_bm && isset($edit_data['lang_discourse'])) ? $edit_data['lang_discourse'] : array(), '#weight' => 20, '#attributes' => array('id' => 'edit-lang-discourse'), '#suffix' => '</div></div>');
		$form['alist'] = array('#title' => '&nbsp;AList?', '#type' => 'checkbox', '#default_value' => $update_bm?$edit_data['alist']:'0',  '#weight' => 13, '#prefix' => '<div class="cb-group">');
		$form['is_at'] = array('#title' => '&nbsp;Is Teacher?', '#type' => 'checkbox', '#default_value' => $update_bm?$edit_data['is_at']:'0',  '#weight' => 14);
		$form['is_foreign'] = array('#title' => '&nbsp;Is Foreign National?', '#type' => 'checkbox', '#default_value' => $update_bm?$edit_data['is_foreign']:'0',  '#weight' => 15, '#access' => !$admin_mode);
		$form['is_willing_to_serve'] = array('#title' => '&nbsp;Willing To Serve?', '#type' => 'checkbox', '#default_value' => $update_bm?$edit_data['is_willing_to_serve']:'0',  '#weight' => 16);
		$form['is_pregnant'] = array('#title' => '&nbsp;Is Pregnant?', '#type' => 'checkbox', '#default_value' => $update_bm?$edit_data['is_pregnant']:'0',  '#weight' => 17, '#suffix' => '</div>');
		$form['mobile'] = array('#title' => 'Mobile', '#type' => 'textfield', '#default_value' => $update_bm?$edit_data['mobile']:'',  '#weight' => 21);
		$form['phone_home'] = array('#title' => 'Phone Home', '#type' => 'textfield', '#default_value' => $update_bm?$edit_data['phone_home']:'', '#weight' => 22);
		/*$form['date_from'] = array('#title' => 'Received From', '#type' => 'date_popup', '#size' => '15', '#weight' => 6, 
			'#default_value' => '', '#date_format' => 'Y-m-d', '#datepicker_options' => array(
	    		'maxDate' => 0, '#required' => 1, 
	    		'dateFormat' => date_popup_format_to_popup('Y-m-d'),
	    	),'#date_year_range' => '-100:-10', '#date_label_position' => 'above',
			'#theme_wrappers' => array('date_popup'), '#suffix' => '');
		$form['date_to'] = array('#title' => 'Received To', '#type' => 'date_popup', '#size' => '15', '#weight' => 6, 
			'#default_value' => '', '#date_format' => 'Y-m-d', '#datepicker_options' => array(
	    		'maxDate' => 0, '#required' => 1, 
	    		'dateFormat' => date_popup_format_to_popup('Y-m-d'),
	    	),'#date_year_range' => '-100:-10', '#date_label_position' => 'above',
			'#theme_wrappers' => array('date_popup'), '#suffix' => '');
		*/
        if($admin_mode)
            $form['sub'] = array('#type' => 'submit', '#value' => 'Schedule Bulk Email', '#weight' => 100);
        else
		  $form['sub'] = array('#type' => 'submit', '#value' => 'Search', '#weight' => 100);

		if ($centre_id <> '' || $admin_mode)
		{
  		$group = 'Advanced';
  		$form['#attributes'] = array('class' => array('container-inline'));
  		$form[$group] = array('#type' => 'fieldset', '#title' => $group,  '#collapsible' => true, '#collapsed' => false, '#weight' => 98);
      $form[$group]['pin'] = array('#title' => 'Pin Code', '#type' => 'textarea', '#default_value' => $update_bm?$edit_data['pin']:'', '#size' => '15', '#weight' => 1, '#description' => 'Enter values in separate lines');
			$form[$group]['city'] = array('#title' => 'City', '#type' => 'textarea', '#default_value' => $update_bm?$edit_data['city']:'', '#size' => '15', '#weight' => 2, '#description' => 'Enter values in separate lines');
			$form[$group]['occupation'] = array('#title' => 'Occupation', '#type' => 'textarea', '#default_value' => $update_bm?$edit_data['occupation']:'', '#size' => '15', '#weight' => 3, '#description' => 'Enter values in separate lines');
			$form[$group]['designation'] = array('#title' => 'Designation', '#type' => 'textarea', '#default_value' => $update_bm?$edit_data['designation']:'', '#size' => '15', '#weight' => 4, '#description' => 'Enter values in separate lines');
			$form[$group]['company'] = array('#title' => 'Company', '#type' => 'textarea', '#default_value' => $update_bm?$edit_data['company']:'', '#size' => '15', '#weight' => 5, '#description' => 'Enter values in separate lines');
      // Least/Max shown as pairs (Least X immediately followed by Max X) in a
      // 4-per-row grid (2-per-row on mobile). The .num-grid wrapper starts on a
      // fresh row; weights interleave so each pair stays together.
      $form[$group]['least_10_day'] = array('#title' => 'Least number of 10 day', '#type' => 'textfield', '#default_value' => $update_bm?$edit_data['least_10_day']:'', '#attributes' => array(' type' => 'number', 'min' => '0', 'max' => '200' ), '#size' => '15', '#weight' => 5.10, '#prefix' => '<div class="num-grid">', );
      $form[$group]['max_10_day'] = array('#title' => 'Max number of 10 day', '#type' => 'textfield', '#default_value' => $update_bm?$edit_data['max_10_day']:'', '#attributes' => array(' type' => 'number', 'min' => '0', 'max' => '300' ), '#size' => '15', '#weight' => 5.11, );
      $form[$group]['least_stp'] = array('#title' => 'Least number of STP', '#type' => 'textfield', '#default_value' => $update_bm?$edit_data['least_stp']:'', '#attributes' => array(' type' => 'number', 'min' => '0', 'max' => '100' ), '#size' => '15', '#weight' => 5.20, );
      $form[$group]['max_stp'] = array('#title' => 'Max number of STP', '#type' => 'textfield', '#default_value' => $update_bm?$edit_data['max_stp']:'', '#attributes' => array(' type' => 'number', 'min' => '0', 'max' => '100' ), '#size' => '15', '#weight' => 5.21, );
      $form[$group]['least_spl'] = array('#title' => 'Least number of SPL', '#type' => 'textfield', '#default_value' => $update_bm?$edit_data['least_spl']:'', '#attributes' => array(' type' => 'number', 'min' => '0', 'max' => '100' ), '#size' => '15', '#weight' => 5.30, );
      $form[$group]['max_spl'] = array('#title' => 'Max number of SPL', '#type' => 'textfield', '#default_value' => $update_bm?$edit_data['max_spl']:'', '#attributes' => array(' type' => 'number', 'min' => '0', 'max' => '100' ), '#size' => '15', '#weight' => 5.31, );
      $form[$group]['least_20_day'] = array('#title' => 'Least number of 20 day', '#type' => 'textfield', '#default_value' => $update_bm?$edit_data['least_20_day']:'', '#attributes' => array(' type' => 'number', 'min' => '0', 'max' => '100' ), '#size' => '15', '#weight' => 5.40, );
      $form[$group]['max_20_day'] = array('#title' => 'Max number of 20 day', '#type' => 'textfield', '#default_value' => $update_bm?$edit_data['max_20_day']:'', '#attributes' => array(' type' => 'number', 'min' => '0', 'max' => '100' ), '#size' => '15', '#weight' => 5.41, );
      $form[$group]['least_30_day'] = array('#title' => 'Least number of 30 day', '#type' => 'textfield', '#default_value' => $update_bm?$edit_data['least_30_day']:'', '#attributes' => array(' type' => 'number', 'min' => '0', 'max' => '100' ), '#size' => '15', '#weight' => 5.50, );
      $form[$group]['max_30_day'] = array('#title' => 'Max number of 30 day', '#type' => 'textfield', '#default_value' => $update_bm?$edit_data['max_30_day']:'', '#attributes' => array(' type' => 'number', 'min' => '0', 'max' => '100' ), '#size' => '15', '#weight' => 5.51, );
      $form[$group]['least_45_day'] = array('#title' => 'Least number of 45 day', '#type' => 'textfield', '#default_value' => $update_bm?$edit_data['least_45_day']:'', '#attributes' => array(' type' => 'number', 'min' => '0', 'max' => '100'), '#size' => '15', '#weight' => 5.60, );
      $form[$group]['max_45_day'] = array('#title' => 'Max number of 45 day', '#type' => 'textfield', '#default_value' => $update_bm?$edit_data['max_45_day']:'', '#attributes' => array(' type' => 'number', 'min' => '0', 'max' => '100'), '#size' => '15', '#weight' => 5.61, );
      $form[$group]['least_60_day'] = array('#title' => 'Least number of 60 day', '#type' => 'textfield', '#default_value' => $update_bm?$edit_data['least_60_day']:'', '#attributes' => array(' type' => 'number', 'min' => '0', 'max' => '100'), '#size' => '15', '#weight' => 5.70, );
      $form[$group]['max_60_day'] = array('#title' => 'Max number of 60 day', '#type' => 'textfield', '#default_value' => $update_bm?$edit_data['max_60_day']:'', '#attributes' => array(' type' => 'number', 'min' => '0', 'max' => '100'), '#size' => '15', '#weight' => 5.71, );
      $form[$group]['least_service'] = array('#title' => 'Least number of Seva', '#type' => 'textfield', '#default_value' => $update_bm?$edit_data['least_service']:'', '#attributes' => array(' type' => 'number', 'min' => '0', 'max' => '200'), '#size' => '15', '#weight' => 5.80, );
      $form[$group]['max_service'] = array('#title' => 'Max number of Seva', '#type' => 'textfield', '#default_value' => $update_bm?$edit_data['max_service']:'', '#attributes' => array(' type' => 'number', 'min' => '0', 'max' => '200'), '#size' => '15', '#weight' => 5.81, '#suffix' => '</div>', );
		}

    if (user_access('mass mail') && $centre_id <> '')
    {
      $group = 'Bulk-Mail';
      $form['#attributes'] = array('class' => array('container-inline'));
      $form[$group] = array('#type' => 'fieldset', '#title' => $group,  '#collapsible' => true, '#collapsed' => false, '#weight' => 99);
      if($update_bm)
      {
        $form['bulk-mail'] = array(
          '#type' => 'hidden',
          '#value' => 1,
        );
        $form['bm_id'] = array(
          '#type' => 'hidden',
          '#value' => $bm_id,
        );
      }
      else
      {
        $form[$group]['bulk-mail'] = array('#title' => 'Bulk-Mail to Search Result?', '#type' => 'checkbox', '#default_value' => '0',  '#weight' => 1,
          '#id' => 'edit-bm-master',
          '#prefix' => '<div class="bm-toggle"><span class="bm-toggle-hint">Tick this to email everyone in the search result. The fields below are used only when this is ticked.</span>',
          '#suffix' => '</div>');
      }

      $form[$group]['bulk_mail_name'] = array('#title' => 'Bulk Mail Batch Name', '#type' => 'textfield', '#default_value' => $update_bm?$edit_data['bulk_mail_name']:'', '#size' => '15', '#weight' => 5.9, '#description' => 'Give a name to this bulk mail batch', '#prefix' => '<div class="bm-gated">');
      $letters = dh_bulk_mail_letter_options($centre_id);
      $form[$group]['letters'] = array('#title' => 'Custom Letter to Send', '#type' => 'select', '#default_value' => $update_bm?$edit_data['letters']:'', '#options' => $letters, '#weight' => 6);
      // Editing a saved bulk mail whose letter cannot be sent any more (inactive, gone, an automatic LC letter): say
      // so and start from Choose, so a new letter must be picked (owner, 26 Nov 2026).
      if ($update_bm && !empty($edit_data['letters']) && !isset($letters[$edit_data['letters']]))
      {
        $gone = dh_bulk_mail_letter_problem($centre_id, $edit_data['letters']).' '.t('Please choose a new letter.');
        $form[$group]['letters']['#default_value'] = '';
        // A line under the box (a #description would become a hover tooltip in the Bootstrap theme).
        $form[$group]['letters']['#suffix'] = '<div class="bm-letter-gone">'.$gone.'</div>';
        drupal_add_css('.bm-letter-gone{color:#a94442;font-weight:bold;font-size:14px;margin:-8px 0 10px}', array('type' => 'inline'));
        if (empty($form_state['input']))
          drupal_set_message($gone, 'warning');
      }
      $form[$group]['bulk-mail-schedule'] = array('#title' => '&nbsp;Bulk-Mail Date?', '#type' => 'date_popup', '#default_value' => $update_bm?$edit_data['bulk-mail-schedule']:'',
        '#date_format' => 'Y-m-d',
        '#default_value' => date('Y-m-d'),
        '#date_year_range' => '+0:+1',
    '#datepicker_options' => array(
        'dateFormat' => date_popup_format_to_popup('Y-m-d'),
      ),
      '#date_label_position' => 'above',
    '#theme_wrappers' => array('date_popup'),
    '#suffix' => '</div>',
        '#weight' => 7);
    }

		$cur_state = array();
		if ($update_bm && isset($edit_data['state']) && is_array($edit_data['state'])) { $cur_state = array_values($edit_data['state']); }
		elseif (isset($form_state['storage']['state']) && is_array($form_state['storage']['state'])) { $cur_state = array_values($form_state['storage']['state']); }

		// Admin bulk email: Course shows the courses of the one chosen centre; it is
		// disabled (and emptied) for no centre or 2+ centres. Changing centres clears it.
		$abm_js = '';
		if ($admin_mode) {
			$abm_js = '
					var ABM_COURSES = ' . drupal_json_encode($abm_courses_by_centre) . ';
					function abmCourses(keep) {
						var cs = $("#edit-abm-centres").val() || [], $c = $("#edit-course"), cur = keep ? ($c.val() || "") : "";
						$c.empty().append(new Option("Choose", "", false, cur === ""));
						if (cs.length === 1) {
							(ABM_COURSES[cs[0]] || []).forEach(function (r) { $c.append(new Option(r[1], r[0], false, String(r[0]) === cur)); });
						}
						$c.prop("disabled", cs.length !== 1).trigger("change.select2");
						$(".abm-course-hint").toggle(cs.length !== 1);
					}
					abmCourses(true);
					$("#edit-abm-centres").on("change", function () { abmCourses(false); });';
		}

		$js = '
			(function ($) {
				$(document).ready(function(){
					$("#edit-course").select2();
					if ($("#edit-abm-centres").length) { $("#edit-abm-centres").select2({ placeholder: "All centres", allowClear: true, width: "260px" }); }'.$abm_js.'
					$("#edit-country").select2({ placeholder: "Choose country(ies)", allowClear: true, width: "220px" });
          $("#edit-nationality").select2({ placeholder: "Choose nationality(ies)", allowClear: true, width: "220px" });
          $("#edit-app-status").select2();
          $("#edit-lang-discourse").select2({ placeholder: "Choose language(s)", allowClear: true, width: "260px" });
          $("#edit-state").select2({ placeholder: "Choose state(s)", allowClear: true, width: "220px" });
          $("#edit-letters").select2({ width: "100%" });   // Custom Letter to Send: type to find a letter
          var STATES = '.drupal_json_encode($states_by_country).';
          var curState = '.drupal_json_encode($cur_state).';
          function fillStates(cc, sel){
            sel = sel || [];
            var $s = $("#edit-state");
            $s.empty();
            (STATES[cc] || []).forEach(function(n){ $s.append(new Option(n, n, false, sel.indexOf(n) > -1)); });
            $s.trigger("change.select2");
          }
          var $city = $("#edit-city"), $pin = $("#edit-pin");
          var $mcHint = $("<div class=\"mc-hint\" style=\"color:#a5281b;font-size:12.5px;margin:2px 0 8px;display:none\">State, City and Pin Code are not available when more than one country is selected.</div>");
          $("#edit-state").closest(".form-item").after($mcHint);
          function setBlocked($el, blocked){
            if(!$el || !$el.length){ return; }
            $el.prop("disabled", blocked);
            if(blocked){ $el.is("select") ? $el.val([]) : $el.val(""); }
            if($el.hasClass("select2-hidden-accessible")){ $el.trigger("change.select2"); }
            $el.closest(".form-item").css("opacity", blocked ? 0.5 : "");
          }
          function applyCountryDeps(){
            var cc = $("#edit-country").val() || [];
            var n = cc.length, multi = n > 1;
            fillStates(n === 1 ? cc[0] : "", n === 1 ? curState : []);
            setBlocked($("#edit-state"), multi);
            setBlocked($city, multi);
            setBlocked($pin, multi);
            $mcHint.toggle(multi);
          }
          applyCountryDeps();
          $("#edit-country").on("change", function(){ applyCountryDeps(); });

          // Bulk-Mail gate: the "Bulk-Mail to Search Result?" checkbox controls
          // whether the batch-name / letter / date fields are usable. When it is
          // not ticked, those fields are disabled and greyed out. Guarded so the
          // edit-schedule screen (where the checkbox is hidden) keeps them on.
          var $bmToggle = $("#edit-bm-master");
          if($bmToggle.length){
            var applyBmGate = function(){
              var on = $bmToggle.is(":checked");
              $(".bm-gated").toggleClass("bm-disabled", !on);
              $(".bm-gated").find("input, select, textarea").prop("disabled", !on);
            };
            $bmToggle.on("change", applyBmGate);
            applyBmGate();
          }
					$("#edit-f-name").focus();

          var old_status_values = [];
          var status = $("#edit-app-status");
          status.on("select2:select", function(event) {
            console.log("inside status select");
            var values = [];
            // copy all option values from selected
            $(event.currentTarget).find("option:selected").each(function(i, selected){
              values[i] = $(selected).text();
            });
            // doing a diff of old_values gives the new values selected
            var last = $(values).not(old_status_values).get();
            // update old_values for future use
            old_status_values = values;


            if($.inArray("Confirmed", last) !== -1)
            {
              console.log("inside last confirm");
              if($.inArray("Expected", values) == -1)
              {
                console.log("inside last confirm Expected");
                values.push("Expected");
              }
              if($.inArray("ReConfirmation", values) == -1)
              {
                console.log("inside last confirm ReConfirmation");
                values.push("ReConfirmation");
              }
              status.val(values).trigger("change");
            }

            // output values (all current values selected)
            console.log("selected values: ", values);
            // output last added value
            console.log("last added: ", last);
          });


				});
			})(jQuery);
		';
		drupal_add_js($js, 'inline');
		return $form;

	}
}

function dh_manageapp_search_form_validate($form, &$form_state) 
{
	$values = $form_state['values'];
	$admin_mode = (arg(0) == 'admin-bulk-mail') && user_access('admin mass mail');
	if (arg(1) <> '')
		$values['centre'] = arg(1);
	// Admin bulk email targets by criteria (blank centre = all centres), so the
	// centre-required and course/name/conf/email-required gates do not apply.
	if (!$admin_mode) {
  	if ($values['centre'] == '')
  	{
    	form_set_error('centre', 'Centre must be selected');
  	}
  	$count = 0;
  	if ( $values['course'] <> '' ) $count++;
  	if ( $values['course'] <> '' ) $count++;
  	if ( $values['f_name'] <> '' ) $count++;
  	if ( $values['l_name'] <> '' ) $count++;
  	if ( $values['conf_no'] <> '' ) $count++;
  	if ( $values['email'] <> '' ) $count++;
  	if ( $values['mobile'] <> '' ) $count++;
  	if ( $values['phone_home'] <> '' ) $count++;
  	if ( $count == 0 && !$values['bulk-mail'])
  		form_set_error('course', 'Please select a Course or Name or Conf No or Email');
	}
	// Admin bulk email: a course only with exactly one chosen centre, and only that centre's course.
	// Checks the POSTED values, which the audience is built from (submit stores the input). A
	// disabled Course box is not posted; $values would then fall back to the saved course.
	$abm_in = $form_state['input'];
	$abm_course = (isset($abm_in['course']) && is_scalar($abm_in['course'])) ? (string) $abm_in['course'] : '';
	if ($admin_mode && (isset($abm_in['course']) && !is_scalar($abm_in['course']) || $abm_course !== '')) {
		$abm_sel = (isset($abm_in['abm_centres']) && is_array($abm_in['abm_centres'])) ? array_values(array_filter(array_map('intval', $abm_in['abm_centres']))) : array();
		if (count($abm_sel) != 1) {
			form_set_error('course', 'Course: choose exactly one centre to pick a course, or leave Course empty.');
		}
		elseif (!ctype_digit($abm_course) || !db_query("select 1 from dh_course where c_id = :c and c_center = :ce and c_deleted = 0", array(':c' => $abm_course, ':ce' => $abm_sel[0]))->fetchField()) {
			form_set_error('course', 'Course: this is not a course of the chosen centre.');
		}
	}

    if($values['bulk-mail'])
    {
      if(!$values['letters'])
        form_set_error('letters', 'Letter must be selected in case of bulk-mail');

      if(!$values['bulk_mail_name'])
        form_set_error('bulk_mail_name', 'Bulk Mail Batch Name is must.');
    }
}

function dh_manageapp_search_form_submit($form, &$form_state)
{
	$form_state['storage'] = $form_state['input'];
	$form_state['rebuild'] = TRUE;
//	drupal_goto("donation-report-results", array('query' => $data));
}

/* The registrar's "R-AT Review" warning on a transferred LC application: the name of the recommending AT who
   transferred it to the registrar, while that AT is still the recommending AT; '' otherwise. An AT's own transfer
   (AT Portal, email link, app) saves the decision "Transfer to Registrar"; DIPI's move when the AT has no email
   address does not, and sending that one back to the same AT is expected. The AT's name at the time of the transfer
   is the last "RecoAT Assigned to" in the Activity Log before the last move to R-ATTransfer. $r needs a_id,
   a_status, al_recommending, al_recommending_approved. */
function dh_lc_transfer_warning_at($r)
{
	if ($r['a_status'] != 'R-ATTransfer' || $r['al_recommending_approved'] != 'Transfer to Registrar' || trim((string) $r['al_recommending']) === '')
		return '';
	$moved = db_query("select max(l_id) from dh_log where l_module = 'Applicant' and l_identifier = :a and l_event = 'Status Change' and l_msg like :m",
		array(':a' => (string) $r['a_id'], ':m' => '%To R-ATTransfer'))->fetchField();
	if (!$moved)
		return '';
	$then = db_query("select l_msg from dh_log where l_module = 'Applicant' and l_identifier = :a and l_event = 'LC Workflow' and l_msg like :p and l_id < :t order by l_id desc limit 1",
		array(':a' => (string) $r['a_id'], ':p' => 'RecoAT Assigned to %', ':t' => $moved))->fetchField();
	if ($then === FALSE)
		return '';
	return strcasecmp(trim(substr($then, strlen('RecoAT Assigned to '))), trim($r['al_recommending'])) == 0 ? $r['al_recommending'] : '';
}

function dh_search_lc ($type = '')
{
	global $user;
	// Only an LC review status from the address reaches the database question.
	$status = dh_search_lc_status($type);
	$centres = array_map('intval', db_query("select uc_center from dh_user_center where uc_user = :u and uc_deleted = 0", array(':u' => $user->uid))->fetchCol());
	if ($status === '' || !$centres)
		return array('out' => array('#markup' => '<p>' . t('Nothing to show.') . '</p>'));
	$where = " a_center in (".implode(",", $centres).") and a_status in ('".$status."')";
	$out = dh_manageapp_search_results( 'applicant', $where, $centres[0], True );

	$form['out'] = array('#markup' => $out, '#weight' => 100 );
	return $form;
}


function dh_manageapp_search_show_app()
{
  $center_id = arg(1);
  $bulk_mail_id = arg(2);
  $app_id = arg(3);
  $where = " a_id='$app_id' and a_center='$center_id' ";
  $out = '<h3>'.l("Back to Bulk-Mail-Log", "bulk-mail/$center_id/$bulk_mail_id/show-log").' | '.l("Back to Bulk-Mail-Schedule", "centre/$center_id/bulk-mail-schedule").' | '.l("Back to Dashboard", "centre/$center_id").'</h3>';
  $out .= dh_manageapp_search_results( 'applicant', $where, $center_id );
  return $out;
}

/**
 * Read-only full view of one application. Shows all applicant details plus the
 * same sub-sections as the applicant-list expand ("+") panel - applied courses,
 * clarifications, activity log and internal review comments - which are pulled
 * in client-side from their existing endpoints. No edit controls.
 */
function dh_application_view($app_id, $at_uid = 0)
{
	global $user;
	$app_id = (int) $app_id;
	$at_uid = (int) $at_uid;

	$q = "select
		a_id, a_conf_no as ConfNo, concat(a_f_name,' ',a_m_name,' ',a_l_name) as fullname,
		a_gender, a_status, a_dob, TIMESTAMPDIFF(YEAR, a_dob, CURDATE()) as age, a_old, a_monk, a_alist, a_photo,
		a_address, a_zip, a_email, a_phone_home, a_phone_office, a_phone_mobile, a_mob_country,
		a_passport, a_voter_id, a_pancard, a_aadhar,
		a_education, a_occupation, a_occupation_past, a_company, a_designation, a_department,
		a_purpose, a_learn_about_vip,
		a_emergency_name, a_emergency_relation, a_emergency_num,
		a_friend_family_details, a_internal_note, a_willing_to_serve, a_extra,
		a_lang_1, a_lang_2, a_lang_3, a_langs, a_lang_discourse, a_created,
		a_lang_1_level, a_lang_2_level, a_lang_3_level, a_lang_discourse_level,
		ci.c_name as City, a_city_str, s.s_name as StateName, co.c_name as Country,
		c.c_name as course_name, c.c_start as course_start,
		ac_teen, ac_10d, ac_stp, ac_spl, ac_20d, ac_30d, ac_45d, ac_60d, ac_tsc, ac_service,
		CONCAT(IFNULL(ac_first_year,''),'-',IFNULL(ac_first_month,''),'-',IFNULL(ac_first_day,''),', ',IFNULL(ac_first_location_str,'')) as first_course,
		CONCAT(IFNULL(ac_last_year,''),'-',IFNULL(ac_last_month,''),'-',IFNULL(ac_last_day,''),', ',IFNULL(ac_last_location_str,'')) as last_course,
		ac_practice_details, ac_first_teacher_str, ac_last_teacher_str,
		aa_section, aa_acco, aa_left, aa_left_on, aa_left_comment,
		ae_desc_physical, ae_desc_mental, ae_desc_medication, ae_desc_special_requirement, ae_desc_addiction_past, ae_seva_details,
		CONCAT_WS(' ', NULLIF(TRIM(ae_desc_other_technique),''), NULLIF(TRIM(ae_desc_other_technique_old),''), NULLIF(TRIM(ae_teach_other_details),'')) as other_technique,
		ae_desc_addiction_current, ae_pregnant, ae_pregnant_detail, ae_id_issued, ae_id_issued_by, ae_nationality,
		ae_father, ae_mother, ae_parent_course, ae_teen_std,
		ae_ch_course, ae_ch_course_detail, ae_ch_practice, ae_ch_practice_detail,
		td.td_key as course_type_key, td.td_val1 as course_type_label, td.td_val2 as course_days,
		al_id, al_at_year, al_committed, al_committed_details, al_exclusive_2yrs, al_exclusive_2yrs_details,
		al_daily_practice_yrs, al_daily_practice_details, al_5_precepts, al_5_precepts_details,
		al_intoxicants, al_sexual_misconduct, al_recent_sat_type,
		al_last_lc_type, al_last_lc_date, al_last_lc_location, al_last_lc_teacher, al_served_other,
		al_relationship, al_relationship_lifelong, al_spouse_name, al_relation_harmonious,
		al_spouse_approve, al_spouse_meditator, al_spouse_other_technique,
		al_left_course, al_left_course_details, al_reduce_practice, al_reduce_practice_details,
		al_personal_tragedy, al_personal_tragedy_details, al_difficulty, al_difficulty_details,
		al_special_req, al_special_req_details, al_additional_info, al_arrival,
		al_recommending, al_recommending_comments, al_recommending_approved,
		al_area_at, al_area_at_comments, al_area_at_approved,
		a_center
		from dh_applicant
		left join dh_applicant_course ac on (a_id=ac_applicant)
		left join dh_applicant_attended aa on (a_id=aa_applicant)
		left join dh_applicant_extra ae on (a_id=ae_applicant)
		left join dh_applicant_lc al on (a_id=al_applicant)
		left join dh_course c on (a_course=c.c_id)
		left join dh_type_detail td on (c.c_course_type=td.td_id)
		left join dh_country co on (a_country=co.c_code)
		left join dh_city ci on (a_city=ci.c_id)
		left join dh_state s on (a_state=s.s_code and a_country=s.s_country)
		where a_id = :id";
	$r = db_query($q, array(':id' => $app_id))->fetchAssoc();
	if (!$r)
		return '<div style="padding:20px">Application not found.</div>';

	/* one labelled field; multi-line text kept readable */
	$fld = function($label, $value) {
		$value = trim((string)$value);
		if ($value === '' || strtolower($value) === 'null') $value = '-';
		else $value = nl2br(check_plain($value));
		return '<div class="av-row"><span class="av-label">'.check_plain($label).'</span><span class="av-val">'.$value.'</span></div>';
	};
	$sec = function($title, $body) {
		return '<div class="av-sec"><h3>'.check_plain($title).'</h3>'.$body.'</div>';
	};
	/* a yes/no flag with an optional free-text detail */
	$yn = function($label, $flag, $detail = '') use ($fld) {
		$v = $flag ? 'Yes' : 'No';
		$detail = trim((string)$detail);
		if ($detail !== '' && strtolower($detail) !== 'null' && $detail !== '-') $v .= ' - '.$detail;
		return $fld($label, $v);
	};
	/* a language with its optional proficiency level: "Hindi (Expert)" */
	$langfmt = function($lang, $level) {
		$lang = trim((string)$lang);
		if ($lang === '') return '';
		$level = trim((string)$level);
		return ($level !== '' && strtolower($level) !== 'null') ? $lang.' ('.$level.')' : $lang;
	};

	$city = $r['City'] ? $r['City'] : $r['a_city_str'];
	$pregnant = $r['ae_pregnant'] ? 'Yes' : 'No';
	if ($r['ae_pregnant'] && !in_array(strtolower(trim((string)$r['ae_pregnant_detail'])), array('', '-', 'no')))
		$pregnant .= ' ('.check_plain($r['ae_pregnant_detail']).' months)';
	$temp = explode(' / ', (string)$r['course_name']); unset($temp[0]);
	$course = implode(' / ', $temp);

	drupal_set_title('Application - '.$r['fullname']);

	$css = '<style>
		.app-view{max-width:1000px;margin:0 auto;padding:0 10px;font-size:14px;color:#222;box-sizing:border-box}
		.app-view *{box-sizing:border-box}
		.app-view h2{margin:0 0 4px}
		.app-view .av-status{color:#555;margin-bottom:16px}
		.av-sec{border:1px solid #ddd;border-radius:6px;margin:0 0 14px;padding:10px 14px;break-inside:avoid}
		.av-sec h3{margin:0 0 8px;font-size:15px;border-bottom:1px solid #eee;padding-bottom:5px}
		.av-grid{display:grid;grid-template-columns:1fr 1fr;gap:2px 24px}
		.av-row{padding:3px 0;border-bottom:1px dotted #f0f0f0}
		.av-label{display:inline-block;min-width:150px;padding-right:10px;color:#666;font-weight:bold;vertical-align:top}
		.av-val{display:inline-block;max-width:100%;word-break:break-word}
		.app-view img{max-width:140px;height:auto}
		.app-view table{border-collapse:collapse;max-width:100%}
		.no-print{margin-bottom:12px}
		/* phones/small tablets: single column, tighter labels, smaller photo */
		@media (max-width:700px){
			.av-grid{grid-template-columns:1fr}
			.av-label{min-width:0;display:block}
			.app-view img{max-width:96px}
		}
		@media print{.no-print{display:none}}
	</style>';
	/* make sure phones scale to device width even if the theme has no viewport meta */
	drupal_add_html_head(array(
		"#tag" => "meta",
		"#attributes" => array("name" => "viewport", "content" => "width=device-width, initial-scale=1"),
	), "dh_app_view_viewport");

	$out  = $css.'<div class="app-view">';
	// Make the browser's print/save-as-PDF default filename follow the app PDF
	// convention: Centre_startdate_type_Applicant-Name.
	$av_course = db_query("select a_course from dh_applicant where a_id=:id", array(':id' => $app_id))->fetchField();
	$av_name = dh_course_file_basename($r['a_center'], $av_course).'_'.application_filename_part($r['fullname']);
	$out .= '<script>document.title='.json_encode($av_name).';</script>';
	$out .= '<div class="no-print"><button type="button" onclick="window.print()">Print</button></div>';
	if ($r['a_photo'] != '')
		$out .= '<img src="'.check_plain(file_create_url("show-photo/".$app_id)).'" alt="photo" style="float:right;max-width:140px;max-height:180px;border:1px solid #ccc;margin-left:12px" />';
	$out .= '<h2>'.check_plain($r['fullname']).($r['ConfNo']?' ('.check_plain($r['ConfNo']).')':'').'</h2>';
	$out .= '<div class="av-status">'.check_plain($r['a_status']).' &middot; '.check_plain($course).'</div>';
	$out .= _dh_tag_widget($app_id, $r['a_center'], $at_uid);
	$out .= _dh_tag_activity($app_id, $at_uid);

	$out .= $sec('Personal', '<div class="av-grid">'.
		$fld('Gender', $r['a_gender']).$fld('Date of Birth', $r['a_dob']).
		$fld('Age', $r['age']).$fld('Nationality', $r['ae_nationality']).
		$fld('Old / New', $r['a_old'] ? 'Old Student' : 'New Student').$fld('Monk / Nun', $r['a_monk'] ? 'Yes' : 'No').
		$fld('A-List', $r['a_alist'] ? 'Yes' : 'No').$fld('Applied On', $r['a_created']).'</div>');

	$out .= $sec('Contact', '<div class="av-grid">'.
		$fld('Address', $r['a_address']).$fld('City / State / Country', trim($city.', '.$r['StateName'].', '.$r['Country'], ', ')).
		$fld('Pin', $r['a_zip']).$fld('Email', $r['a_email']).
		$fld('Mobile', dh_format_mobile($r['a_mob_country'], $r['a_phone_mobile'])).$fld('Home Phone', $r['a_phone_home']).
		$fld('Office Phone', $r['a_phone_office']).'</div>');

	$out .= $sec('Identification', '<div class="av-grid">'.
		$fld('Passport', $r['a_passport']).$fld('Voter ID', $r['a_voter_id']).
		$fld('PAN', $r['a_pancard']).$fld('Aadhaar', $r['a_aadhar']).
		$fld('ID Issued Date', $r['ae_id_issued']).$fld('ID Issued By', $r['ae_id_issued_by']).'</div>');

	$out .= $sec('Background', '<div class="av-grid">'.
		$fld('Education', $r['a_education']).$fld('Occupation', $r['a_occupation']).
		$fld('Past Occupation', $r['a_occupation_past']).$fld('Company', $r['a_company']).
		$fld('Designation', $r['a_designation']).$fld('Department', $r['a_department']).'</div>');

	$out .= $sec('Emergency Contact', '<div class="av-grid">'.
		$fld('Name', $r['a_emergency_name']).$fld('Relation', $r['a_emergency_relation']).
		$fld('Number', $r['a_emergency_num']).'</div>');

	$out .= $sec('Course History', '<div class="av-grid">'.
		$fld('10-Day', $r['ac_10d']).$fld('Teen', $r['ac_teen']).
		$fld('STP', $r['ac_stp']).$fld('Special', $r['ac_spl']).
		$fld('TSC', $r['ac_tsc']).$fld('20-Day', $r['ac_20d']).
		$fld('30-Day', $r['ac_30d']).$fld('45-Day', $r['ac_45d']).
		$fld('60-Day', $r['ac_60d']).$fld('Service', $r['ac_service']).
		$fld('First Course', $r['first_course']).$fld('First Teacher', $r['ac_first_teacher_str']).
		$fld('Last Course', $r['last_course']).$fld('Last Teacher', $r['ac_last_teacher_str']).
		$fld('Practice Details', $r['ac_practice_details']).$fld('Other Courses Served', $r['ae_seva_details']).'</div>');

	$out .= $sec('Health', '<div class="av-grid">'.
		$fld('Physical', $r['ae_desc_physical']).$fld('Mental', $r['ae_desc_mental']).
		$fld('Medication', $r['ae_desc_medication']).$fld('Intoxicants (current)', $r['ae_desc_addiction_current']).
		$fld('Past Addiction', $r['ae_desc_addiction_past']).$fld('Other Techniques', $r['other_technique']).
		$fld('Pregnancy', $pregnant).$fld('Special Requirement', $r['ae_desc_special_requirement']).'</div>');

	$out .= $sec('Languages', '<div class="av-grid">'.
		$fld('Discourse Language', $langfmt($r['a_lang_discourse'], $r['a_lang_discourse_level'])).
		$fld('Language 1', $langfmt($r['a_lang_1'], $r['a_lang_1_level'])).
		$fld('Language 2', $langfmt($r['a_lang_2'], $r['a_lang_2_level'])).
		$fld('Language 3', $langfmt($r['a_lang_3'], $r['a_lang_3_level'])).
		$fld('Other Languages', $r['a_langs']).'</div>');

	$out .= $sec('Other', '<div class="av-grid">'.
		$fld('Willing to Serve', $r['a_willing_to_serve'] ? 'Yes' : 'No').$fld('Accommodation', trim($r['aa_section'].'-'.$r['aa_acco'], '-')).
		$fld('How Heard of Vipassana', $r['a_learn_about_vip']).$fld('Reason for Course', $r['a_purpose']).
		$fld('Friend / Family', $r['a_friend_family_details']).$fld('Other Info', $r['a_extra']).
		$fld('Internal Note', $r['a_internal_note']).'</div>');

	/* Course Left: shown only when the applicant left (aa_left set). Mirrors the
	   edit page's "Course Left" fieldset (aa_left / aa_left_on / aa_left_comment). */
	if ($r['aa_left'])
	{
		$left_on = trim((string)$r['aa_left_on']);
		if (substr($left_on, -9) === ' 00:00:00') $left_on = substr($left_on, 0, 10);
		/* course day the applicant left on: the course start date counts as Day 0 */
		$cs = DateTime::createFromFormat('!Y-m-d', substr((string)$r['course_start'], 0, 10));
		$lo = ($left_on !== '') ? DateTime::createFromFormat('!Y-m-d', substr($left_on, 0, 10)) : false;
		if ($cs && $lo) {
			$day = (int)$cs->diff($lo)->format('%r%a');
			if ($day >= 0) $left_on .= ' (Day '.$day.')';
		}
		$out .= $sec('Course Left', '<div class="av-grid">'.
			'<div class="av-row"><span class="av-label">Left the Course</span><span class="av-val"><input type="checkbox" checked disabled> Yes</span></div>'.
			$fld('Left On', $left_on).
			$fld('Reason', $r['aa_left_comment']).'</div>');
	}

	/* ---- course-type-specific details ---- */

	/* Children / Teen course: parent contacts, whether a parent has sat a course,
	   and the child's school standard. */
	if (in_array($r['course_type_key'], array('Child-Teen', '7-DayTeen')))
	{
		$out .= $sec('Children / Teen Details', '<div class="av-grid">'.
			$fld('School Standard', $r['ae_teen_std']).
			$yn('Parent has done a course', $r['ae_parent_course']).
			$yn('Attended a children\'s course', $r['ae_ch_course'], $r['ae_ch_course_detail']).
			$yn('Practices Anapana', $r['ae_ch_practice'], $r['ae_ch_practice_detail']).
			$fld('Father Contact', $r['ae_father']).
			$fld('Mother Contact', $r['ae_mother']).'</div>');
	}

	/* Long course (20-day and above): the LC questionnaire + AT recommendation. */
	if ((int)$r['course_days'] >= 20)
	{
		if (!$r['al_id'])
			$out .= $sec('Long Course Details', '<em>No long-course questionnaire on record.</em>');
		else
		{
			$lc  = '<div class="av-grid">'.
				$fld('AT Year', $r['al_at_year']).
				$fld('Recent Sitting Type', $r['al_recent_sat_type']).
				$yn('Committed to the path', $r['al_committed'], $r['al_committed_details']).
				$yn('Exclusive to technique (2 yrs)', $r['al_exclusive_2yrs'], $r['al_exclusive_2yrs_details']).
				$fld('Daily Practice', trim($r['al_daily_practice_yrs'].' '.$r['al_daily_practice_details'])).
				$yn('Maintains 5 Precepts', $r['al_5_precepts'], $r['al_5_precepts_details']).
				$yn('Avoids Intoxicants', $r['al_intoxicants']).
				$yn('Abstains Sexual Misconduct', $r['al_sexual_misconduct']).
				$fld('Served Other', $r['al_served_other']).
				$fld('Arrival', $r['al_arrival']).'</div>';
			$lc .= '<h4 style="margin:12px 0 4px">Last Long Course</h4><div class="av-grid">'.
				$fld('Type', $r['al_last_lc_type']).$fld('Date', $r['al_last_lc_date']).
				$fld('Location', $r['al_last_lc_location']).$fld('Teacher', $r['al_last_lc_teacher']).'</div>';
			$lc .= '<h4 style="margin:12px 0 4px">Relationship</h4><div class="av-grid">'.
				$yn('In a relationship', $r['al_relationship']).$yn('Lifelong', $r['al_relationship_lifelong']).
				$fld('Spouse Name', $r['al_spouse_name']).$yn('Harmonious', $r['al_relation_harmonious']).
				$yn('Spouse Approves', $r['al_spouse_approve']).$yn('Spouse Meditates', $r['al_spouse_meditator']).
				$yn('Spouse Other Technique', $r['al_spouse_other_technique']).'</div>';
			$lc .= '<h4 style="margin:12px 0 4px">History</h4><div class="av-grid">'.
				$yn('Left a course before', $r['al_left_course'], $r['al_left_course_details']).
				$yn('Reduced practice', $r['al_reduce_practice'], $r['al_reduce_practice_details']).
				$yn('Personal tragedy', $r['al_personal_tragedy'], $r['al_personal_tragedy_details']).
				$yn('Difficulty', $r['al_difficulty'], $r['al_difficulty_details']).
				$yn('Special requirements', $r['al_special_req'], $r['al_special_req_details']).
				$fld('Additional Info', $r['al_additional_info']).'</div>';
			$lc .= '<h4 style="margin:12px 0 4px">AT Recommendation</h4><div class="av-grid">'.
				$fld('Recommending AT', trim($r['al_recommending'].($r['al_recommending_approved'] ? ' ('.$r['al_recommending_approved'].')' : ''))).
				$fld('Recommending Comments', $r['al_recommending_comments']).
				$fld('Area AT', trim($r['al_area_at'].($r['al_area_at_approved'] ? ' ('.$r['al_area_at_approved'].')' : ''))).
				$fld('Area AT Comments', $r['al_area_at_comments']).'</div>';
			$out .= $sec('Long Course Details', $lc);
		}
	}

	/* sub-sections reused from the "+" panel endpoints, loaded client-side */
	$out .= $sec('Applied Courses', '<div class="applied-courses-'.$app_id.'">Loading...</div>');
	$out .= $sec('Clarifications', '<div class="clarification-response-'.$app_id.'">Loading...</div>');
	$out .= $sec('Internal Review Comments', '<div class="internal-reviews-'.$app_id.'">Loading...</div>');
	$out .= $sec('Activity Log', '<div class="activity-log-'.$app_id.'">Loading...</div>');

	$out .= '</div>';

	// Assets for editing one's own review comment inline (Edit link in the list).
	drupal_add_js( libraries_get_path("ckeditor"). "/ckeditor.js");
	drupal_add_css( drupal_get_path('module', 'dh_manageapp'). "/css/jquery-confirm.min.css");
	drupal_add_css( drupal_get_path('module', 'dh_manageapp'). "/css/jquery-confirm-responsive.css");
	drupal_add_js( drupal_get_path('module', 'dh_manageapp'). "/js/jquery-confirm.min.js");
	drupal_add_js( drupal_get_path('module', 'dh_manageapp'). "/js/review-edit.js");

	$js = 'jQuery(function($){
		$(".applied-courses-'.$app_id.'").load("/app-courses/'.$app_id.'");
		$(".clarification-response-'.$app_id.'").load("/app-clarifications/'.$app_id.'");
		$(".activity-log-'.$app_id.'").load("/app-activity/'.$app_id.'");
		$(".internal-reviews-'.$app_id.'").load("/applicant-reviews/'.$app_id.'");
	});';
	drupal_add_js($js, 'inline');

	return $out;
}


/* ---------------------------------------------------------------------------------------------------------
 * Values a search page takes from the address or from its number boxes. Only known values get into the
 * database question; anything else is ignored, so nothing typed into the address can change the question
 * or show up on the page. The question stays exactly the same for every link DIPI itself makes.
 * Tested by tests/test-search-sql-input.php.
 * ------------------------------------------------------------------------------------------------------- */

/** Status words from ?s= (comma separated): one word of letters and digits, hyphens only between them
 * ("Clarification-Response", "A-ATReview"), like every status name in DIPI. */
function dh_search_status_list($s)
{
	$out = array();
	if (!is_string($s))
		return $out;
	foreach (explode(',', $s) as $v) {
		$v = trim($v);
		if (strlen($v) <= 50 && preg_match('/^[A-Za-z][A-Za-z0-9]*(?:-[A-Za-z0-9]+)*$/', $v) && !in_array($v, $out, TRUE))
			$out[] = $v;
	}
	return $out;
}

/** One value from a fixed list ($allowed), else ''. */
function dh_search_choice($v, $allowed)
{
	return (is_string($v) && in_array($v, $allowed, TRUE)) ? $v : '';
}

/**
 * search-course/{centre}/{course}: the database question (where) and the page heading (msg) from the
 * address values in $req (= $_REQUEST): s status list, g gender (M/F), t old/new (1/0), at applicant
 * type (s = servers), d list type (s = students). A user who may see only one gender always gets that one.
 */
function dh_search_course_filter($course_id, $req)
{
	$get = function ($k) use ($req) { return isset($req[$k]) ? $req[$k] : NULL; };
	$statuses = dh_search_status_list($get('s'));
	$old = dh_search_choice($get('t'), array('0', '1'));
	$app_type = '';
	if ($get('at') !== NULL)
		$app_type = ($get('at') === 's') ? 'Sevak' : 'Student';
	$type = ($get('d') === 's') ? 'student' : 'applicant';
	if (!(user_access('access male') && user_access('access female')))
		$gender = user_access('access male') ? 'M' : 'F';
	else
		$gender = dh_search_choice($get('g'), array('M', 'F'));

	$where = ' ' . ($type == 'student' ? 'sc_course' : 'a_course') . '=' . (int) $course_id;
	$msg = '';
	if ($app_type <> '')
		$where .= " and a_type='$app_type'";
	if ($statuses) {
		if ($type == 'applicant') {
			$conn = Database::getConnection();
			$where .= ' and a_status IN (' . implode(',', array_map(array($conn, 'quote'), $statuses)) . ') ';
			$msg .= 'Status: ' . implode(',', $statuses);
		}
	}
	else
		$msg .= 'Status: All';
	if ($gender <> '') {
		$where .= ' and ' . ($type == 'student' ? 's_gender' : 'a_gender') . " ='$gender' ";
		$msg .= ', Gender: ' . ($gender == 'M' ? 'Male' : 'Female');
	}
	if ($old <> '') {
		// students: s_first is 1 for a new student
		$where .= ($type == 'student') ? " and s_first ='" . ($old ? '' : '1') . "' " : " and a_old ='$old' ";
		$msg .= $old ? 'Old' : 'New';
	}
	return array('type' => $type, 'where' => $where, 'msg' => $msg);
}

/** Search form "Least/Max number of ..." boxes: whole numbers only (they go into the question without quotes). Empty or 0 = not used. */
function dh_search_count_where($storage)
{
	$cols = array('10_day' => 'ac_10d', 'stp' => 'ac_stp', 'spl' => 'ac_spl', '20_day' => 'ac_20d', '30_day' => 'ac_30d',
		'45_day' => 'ac_45d', '60_day' => 'ac_60d', 'service' => 'ac_service');
	$where = '';
	foreach (array('least' => '>=', 'max' => '<=') as $k => $op)
		foreach ($cols as $box => $col)
			if (isset($storage[$k . '_' . $box]) && $storage[$k . '_' . $box])
				$where .= " and ac.$col $op " . (int) $storage[$k . '_' . $box] . ' ';
	return $where;
}

/** search-lc/{status}: the LC review status named in the address (any letter case), or '' when it is not one. */
function dh_search_lc_status($type)
{
	if (!is_string($type) || $type === '')
		return '';
	foreach (db_query("select td_key from dh_type_detail where td_type = 'COURSE-LC-STATUS'")->fetchCol() as $s)
		if (strcasecmp($s, $type) === 0)
			return $s;
	return '';
}

/**
 * The letters the search page's status popup offers, by status: array(l_event => array(array('id', 'status' = the
 * letter name, 'type' = course type (0 = all types), 'nosubj' when the subject is empty))). Active letters of $centre
 * only. The automatic LC letters have their own status (LC Automatic, inc/letter-protect.inc), which no application
 * has, so they are never offered.
 */
function dh_search_status_letters($centre)
{
	$letters = array();
	$res = db_query("select l_id, l_event, l_name, l_course_type, l_subject from dh_letter where l_center = :c and l_deleted = 0 order by l_event, l_name",
		array(':c' => (int) $centre));
	while ($l = $res->fetchAssoc())
	{
		// The popup offers only letters for the row's course type or for all types.
		$item = array('id' => $l['l_id'], 'status' => $l['l_name'], 'type' => (int) $l['l_course_type']);
		// An empty subject = no letter at send time (dh_get_letter): the "no letter" note needs to know.
		if ($l['l_subject'] == '')
			$item['nosubj'] = 1;
		$letters[$l['l_event']][] = $item;
	}
	return $letters;
}

/**
 * The "Custom Letter to Send" choices of bulk email: 'Choose', then the centre's active Custom letters by name (the
 * automatic LC letters have their own status, LC Automatic). The same rule as dh_bulk_mail_letter_problem()
 * (inc/bulk-mail.inc), which the send checks again on the day.
 */
function dh_bulk_mail_letter_options($centre_id)
{
	$letters = db_query("select l_id, l_name from dh_letter where l_center = :c and l_event = 'Custom' and l_deleted = 0 order by l_name, l_id",
		array(':c' => (int) $centre_id))->fetchAllKeyed();
	return array('' => 'Choose') + $letters;
}
