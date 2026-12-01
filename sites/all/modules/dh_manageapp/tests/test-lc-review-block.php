<?php
// AT Portal, long-course review page (lc-review/app/%): the teacher's name before that teacher's comment (1 Dec 2026, a
// senior teacher's request: the decision is weighed by who made it). The name goes with the comment only once that step
// is decided; a step that is open again after a transfer may still hold the former teacher's comment.
// The email page of the same review: test-applicant-lc-pages.php R21-R35.
// Run from the Drupal root: php7.4 sites/all/modules/dh_manageapp/tests/test-lc-review-block.php
require __DIR__ . '/lib.php';

$page = function ($over = array()) {
  $data = $over + array('Name' => 'Zzq Person', 'a_uri' => '', 'a_photo' => '', 'a_type' => 'SITTING', 'c_name' => 'Zzq Course', 'a_email' => 'zzq@example.invalid', 'a_mob_country' => '', 'a_phone_mobile' => '',
    'City' => 'Zzq', 'State' => 'Zzq', 'Country' => 'Zzq', 'DOB' => '1 Jan, 1980', 'Age' => 46, 'al_reco_status' => 'Approved', 'al_area_status' => 'Pending', 'referral' => 0,
    'al_recommending' => 'Zzq Recoteacher', 'al_recommending_approved' => 'Approved', 'al_recommending_comments' => '', 'al_area_at' => 'Zzq Areateacher', 'al_area_at_approved' => 'Pending', 'al_area_at_comments' => '')
    + array_fill_keys(array('ac_10d', 'ac_stp', 'ac_20d', 'ac_30d', 'ac_45d', 'ac_60d', 'ac_service', 'ac_spl', 'ac_tsc'), 0)
    + array_fill_keys(array('al_committed', 'al_exclusive_2yrs', 'al_5_precepts', 'al_intoxicants', 'al_sexual_misconduct', 'al_spouse_approve'), 1)
    + array_fill_keys(array('al_left_course', 'al_left_course_details', 'al_reduce_practice', 'al_personal_tragedy'), 0);
  return theme('lc-review', array('data' => $data));
};
$text = function ($html) { return trim(preg_replace('/\s+/', ' ', html_entity_decode(strip_tags(str_replace('<', ' <', $html)), ENT_QUOTES, 'UTF-8'))); };
// the part after the course counts: the comments
$tail = function ($over = array()) use ($page, $text) { $html = $page($over); return $text(substr($html, (int) strrpos($html, '</table>'))); };

echo "Recommending AT\n";
t_eq($tail(array('al_recommending_comments' => 'Knows the student well.')), 'Recommending AT: Zzq Recoteacher Comments: Knows the student well.', 'B1 approved with a comment: the name, then the comment');
t_eq($tail(), 'Recommending AT: Zzq Recoteacher No comments given', 'B2 approved without a comment: the name and "No comments given"');
t_eq($tail(array('al_recommending_comments' => " \n ")), 'Recommending AT: Zzq Recoteacher No comments given', 'B3 ... the same for spaces only');
t_eq($tail(array('al_recommending_comments' => NULL)), 'Recommending AT: Zzq Recoteacher No comments given', 'B4 ... and for a comment never set');
t_eq($tail(array('al_recommending_approved' => 'Rejected', 'al_recommending_comments' => 'Not ready')), 'Recommending AT: Zzq Recoteacher Comments: Not ready', 'B5 rejected: the same');
t_eq($tail(array('al_recommending_approved' => 'Pending')), '', 'B6 not decided, no comment: nothing, as before');
t_eq($tail(array('al_recommending_approved' => NULL)), '', 'B7 ... the same without a status');
t_eq($tail(array('al_recommending_approved' => 'Pending', 'al_recommending_comments' => 'From the former teacher')), 'Recommending AT Comments: From the former teacher',
  'B8 open again after a transfer: the left-over comment without the present teacher\'s name, as before');
t_eq($tail(array('al_recommending_approved' => 'Transfer to Registrar', 'al_recommending_comments' => 'I do not know them')), 'Recommending AT Comments: I do not know them',
  'B9 with the registrar (the centre may already have put the next teacher): without a name, as before');
t_eq($tail(array('al_recommending' => ' ', 'al_recommending_comments' => 'ok')), 'Recommending AT: name not given Comments: ok', 'B10 no name saved: said so');
t_eq($tail(array('al_recommending_comments' => 'Approved by user "abc" on behalf of "Zzq Recoteacher" with comment: fine')),
  'Recommending AT: Zzq Recoteacher Comments: Approved by user "abc" on behalf of "Zzq Recoteacher" with comment: fine', 'B11 decided by someone else: the note stays in the comment');

echo "Area AT\n";
t_eq($tail(array('al_recommending_comments' => 'Good', 'al_area_at_approved' => 'Approved', 'al_area_at_comments' => 'Agreed')),
  'Recommending AT: Zzq Recoteacher Comments: Good Area AT: Zzq Areateacher Comments: Agreed', 'B12 both decided: each comment after its own teacher\'s name');
t_eq($tail(array('al_area_at_approved' => 'Approved')), 'Recommending AT: Zzq Recoteacher No comments given Area AT: Zzq Areateacher No comments given', 'B13 both without a comment');
t_eq($tail(array('al_area_at_approved' => 'Rejected', 'al_area_at_comments' => 'Too soon')), 'Recommending AT: Zzq Recoteacher No comments given Area AT: Zzq Areateacher Comments: Too soon', 'B14 rejected by the Area AT');
t_eq($tail(array('al_recommending_approved' => 'Pending', 'al_area_at_comments' => 'Old')), 'Area AT Comments: Old', 'B15 not decided, left-over comment: without a name, as before');

echo "Shown as text\n";
$html = $page(array('al_recommending' => "Zzq D'Reco <i>x</i>", 'al_recommending_comments' => "Sits & serves <script>zzq()</script>\nSecond line"));
t_ok(strpos($html, '<script>zzq') === FALSE && strpos($html, '<i>x') === FALSE, 'B16 HTML in the name or the comment is not run');
t_ok(strpos($text($html), "Recommending AT: Zzq D'Reco <i>x</i> Comments: Sits & serves <script>zzq()</script> Second line") !== FALSE, 'B17 ... but shown as typed');
t_ok(preg_match('/script&gt;\s*<br ?\/?>\s*Second line/', $html) === 1, 'B18 line breaks are kept');
$html = $page(array('al_recommending_comments' => 'विद्यार्थी को जानते हैं'));
t_ok(strpos($html, 'विद्यार्थी को जानते हैं') !== FALSE, 'B19 a comment in another script is unchanged');

echo "The rest of the page\n";
$t = $text($page(array('al_reco_status' => 'Approved ( Zzq Recoteacher )')));
t_ok(strpos($t, 'Recommending AT Status Approved ( Zzq Recoteacher ) Area Teacher Status Pending') !== FALSE && strpos($t, 'Course Details') !== FALSE, 'B20 the rows at the top are as before');
t_done();
