<?php
// A teacher's review link only in that teacher's own review letter (owner, 29 Nov 2026: "one link per letter").
// Sending (letters.inc dh_get_letter): [ReviewLink] gives the link of the LETTER's own review step, and only when the
// letter goes to that step's teacher - the Recommending Review letter (R-ATReview) to the Recommending AT, the Area letter
// (A-ATReview) to the Area AT. A review letter sent to the other step's teacher is not sent. Every other letter (LC
// Admin, student, ...) gets no link. The raw codes [RAuth] / [AAuth] are retired: never filled, in no letter.
// Editor (letter-check.inc): [RAuth] / [AAuth] are refused in every letter and centre letter field; [ReviewLink] only
// in the review letters, as before.
// Letters are RECORDED instead of sent ($GLOBALS['dh_letter_capture']). Made-up data, always rolled back.
// Run: php7.4 sites/all/modules/dh_manageapp/tests/test-lc-review-link-letter.php
require __DIR__ . '/lib.php';

$GLOBALS['conf']['dh_lc_review_link_r'] = 'https://zzqtest.invalid/r/';
$GLOBALS['conf']['dh_lc_review_link_a'] = 'https://zzqtest.invalid/a/';
$GLOBALS['conf']['mailgun_key'] = 'zzq-no-mail';

t_in_txn(function () {
  $cen = t_make_centre();
  db_update('dh_center')->fields(array('c_lc_admin_email' => 'zzqtest-lcadmin@example.invalid'))->condition('c_id', $cen)->execute();
  foreach (array(array('ZZQ9', 'M', 'Recoteacher'), array('ZZQ8', 'F', 'Areateacher')) as $t)
    db_insert('dh_teacher')->fields(array('t_code' => $t[0], 't_gender' => $t[1], 't_f_name' => 'Zzq', 't_l_name' => $t[2], 't_status' => 'Active',
      't_email' => 'zzqtest-' . strtolower($t[2]) . '@example.invalid', 't_created_by' => 0, 't_updated_by' => 0))->execute();
  $now = date('Y-m-d H:i:s');
  $all = '<p>Link [ReviewLink] / old r: https://zzqtest.invalid/r-review/[RAuth] / old a: https://zzqtest.invalid/a-review/[AAuth]</p>';
  $letter = function ($event, $name) use ($cen, $now, $all) {
    return (int) db_insert('dh_letter')->fields(array('l_center' => $cen, 'l_name' => $name, 'l_event' => $event, 'l_course_type' => 0, 'l_subject' => 'Zzqtest ' . $name,
      'l_body' => $all, 'l_sms' => 'SMS [ReviewLink] [RAuth] [AAuth]', 'l_deleted' => 0, 'l_created' => $now, 'l_created_by' => 0, 'l_updated' => $now, 'l_updated_by' => 0))->execute();
  };
  $reco_l = $letter('R-ATReview', 'Recommending Review');
  $area_l = $letter('A-ATReview', 'Area Teacher Review');
  $admin_l = $letter('LC Automatic', 'LC Admin Notification');
  $stud_l = $letter('Custom', 'Zzqtest student letter');
  $course = t_make_course(array('c_center' => $cen, 'c_course_type' => 13, 'c_start' => date('Y-m-d', strtotime('+20 days')), 'c_end' => date('Y-m-d', strtotime('+65 days'))));
  $aid = t_make_applicant($course, array('a_attended' => 0, 'a_status' => 'R-ATReview', 'a_email' => 'zzqtest-rl@example.invalid'));
  db_insert('dh_applicant_lc')->fields(array('al_applicant' => $aid, 'al_recommending' => 'Zzq Recoteacher', 'al_recommending_approved' => 'Pending',
    'al_area_at' => 'Zzq Areateacher', 'al_area_at_approved' => 'Pending'))->execute();
  $send = function ($type, $event, $lid) use ($aid) {
    $GLOBALS['dh_letter_capture'] = array();
    dh_send_letter($type, $aid, $event, $lid);
    $c = $GLOBALS['dh_letter_capture'];
    unset($GLOBALS['dh_letter_capture']);
    return $c ? $c[0]['subject'] . "\n" . $c[0]['body'] . "\n" . $c[0]['sms'] : NULL;
  };
  $codes = function () use ($aid) { return db_query("select al_recommending_auth r, al_area_auth a from dh_applicant_lc where al_applicant = :a", array(':a' => $aid))->fetchAssoc(); };
  $nothing = function ($text, $codes) {   // no link, no code, no raw field left
    return $text !== NULL && strpos($text, 'zzqtest.invalid/r/') === FALSE && strpos($text, 'zzqtest.invalid/a/') === FALSE
      && strpos($text, (string) $codes['r']) === FALSE && strpos($text, (string) $codes['a']) === FALSE
      && strpos($text, '[RAuth]') === FALSE && strpos($text, '[AAuth]') === FALSE && strpos($text, '[ReviewLink]') === FALSE;
  };

  // --- sending
  $t = $send('r-teacher', 'R-ATReview', 0);
  $c = $codes();
  t_ok($t !== NULL && strpos($t, 'Link https://zzqtest.invalid/r/' . $c['r']) !== FALSE, 'S1 Recommending Review letter to the Recommending AT: [ReviewLink] = the Recommending link');
  t_ok($t !== NULL && strpos($t, (string) $c['a']) === FALSE && strpos($t, 'zzqtest.invalid/a/') === FALSE, 'S2 ... and nothing of the Area step');
  t_ok($t !== NULL && strpos($t, '[RAuth]') === FALSE && strpos($t, '[AAuth]') === FALSE && substr_count($t, (string) $c['r']) == 2
    && strpos($t, 'r-review/' . $c['r']) === FALSE, 'S3 ... the old raw codes are not filled (retired): the Recommending code is only in the two [ReviewLink] (text and SMS)');
  $t = $send('a-teacher', 'A-ATReview', 0);
  $c = $codes();
  t_ok($t !== NULL && strpos($t, 'Link https://zzqtest.invalid/a/' . $c['a']) !== FALSE && strpos($t, (string) $c['r']) === FALSE && substr_count($t, (string) $c['a']) == 2,
    'S4 Area letter to the Area AT: only the Area link');
  t_eq($send('r-teacher', 'Custom', $area_l), NULL, 'S5 the Area letter sent to the Recommending AT: not sent');
  t_ok((bool) db_query("select 1 from dh_log where l_identifier = :a and l_msg = 'Letter not sent: this review letter is for the other review step'", array(':a' => (string) $aid))->fetchField(), 'S6 ... and logged');
  t_eq($send('a-teacher', 'Custom', $reco_l), NULL, 'S7 the Recommending letter sent to the Area AT: not sent');
  t_ok($nothing($send('lc-admin', 'Custom', $admin_l), $codes()), 'S8 LC Admin email: no link, no code (fields come out empty)');
  t_ok($nothing($send('applicant', 'Custom', $stud_l), $codes()), 'S9 student letter: no link, no code');
  t_ok($nothing($send('applicant', 'Custom', $reco_l), $codes()), 'S10 even the review letter itself sent to the student: no link, no code');

  // --- the letter editor's check
  $err = function ($letter, $raw) { return (bool) array_filter(dh_letter_check(5, $letter), function ($x) use ($raw) { return $x['level'] == 'error' && $x['raw'] == $raw; }); };
  t_ok($err(array('l_event' => 'R-ATReview', 'l_body' => '<p>[ReviewLink] [RAuth]</p>'), '[RAuth]'), 'E1 [RAuth] in the Recommending letter: refused');
  t_ok($err(array('l_event' => 'A-ATReview', 'l_body' => '<p>[ReviewLink]</p>', 'l_sms' => 'x [AAuth]'), '[AAuth]'), 'E2 [AAuth] in the Area letter (SMS too): refused');
  t_ok($err(array('l_event' => 'R-ATReview', 'l_body' => '<p>[ReviewLink] https://x.invalid/a-review/[AAuth]</p>'), '[AAuth]'), 'E3 the Area code in the Recommending letter: refused');
  t_ok($err(array('l_event' => 'LC Automatic', 'l_body' => '<p>[AAuth]</p>'), '[AAuth]'), 'E4 [AAuth] in another letter: refused');
  t_ok($err(array('lf_value' => 'https://x.invalid/r-review/[RAuth]'), '[RAuth]'), 'E5 [RAuth] in a centre letter field: refused');
  t_ok(!array_filter(dh_letter_check(5, array('l_event' => 'R-ATReview', 'l_body' => '<p>Please click [ReviewLink]</p>', 'l_sms' => 'Click [ReviewLink]')),
    function ($x) { return $x['level'] == 'error'; }), 'E6 a review letter with only [ReviewLink] (text and SMS): no error');
  t_ok($err(array('l_event' => 'Received', 'l_body' => '<p>[ReviewLink]</p>'), '[ReviewLink]'), 'E7 [ReviewLink] outside the review letters: still refused');
});
t_done();
