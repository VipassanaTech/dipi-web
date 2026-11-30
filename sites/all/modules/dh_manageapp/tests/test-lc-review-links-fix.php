<?php
// One-time clean-up (29 Nov 2026, inc/lc-review-links-fix.inc): every teacher review letter carries its link ONLY as
// [ReviewLink]. In the review letters (status R-ATReview / A-ATReview, any centre, also deleted ones) every typed link
// that ends in the letter's own raw code ([RAuth] in the Recommending letter, [AAuth] in the Area letter) - in the
// subject, the text or the SMS - becomes [ReviewLink]. Anything else that still holds a review field or link is only
// reported, for a look by hand: a raw code left in a review letter (bare, or the other step's), a non-review letter, a
// centre's own letter field. The change is written as System (Letter Change Log) and can be undone from the backup.
// Made-up centre and letters, always rolled back.
// Run: php7.4 sites/all/modules/dh_manageapp/tests/test-lc-review-links-fix.php
require __DIR__ . '/lib.php';
require_once DRUPAL_ROOT . '/sites/all/modules/dh_manageapp/inc/lc-review-links-fix.inc';

t_in_txn(function () {
  $cen = t_make_centre();
  $now = date('Y-m-d H:i:s');
  $letter = function ($event, $name, $subject, $body, $sms, $deleted = 0) use ($cen, $now) {
    return (int) db_insert('dh_letter')->fields(array('l_center' => $cen, 'l_name' => $name, 'l_event' => $event, 'l_course_type' => 0, 'l_subject' => $subject,
      'l_body' => $body, 'l_sms' => $sms, 'l_deleted' => $deleted, 'l_created' => $now, 'l_created_by' => 0, 'l_updated' => $now, 'l_updated_by' => 0))->execute();
  };
  $get = function ($id) { return db_query("select l_subject s, l_body b, l_sms m, l_updated_by u from dh_letter where l_id = :l", array(':l' => $id))->fetchAssoc(); };
  $acts = function ($plan, $do) { return array_values(array_filter($plan, function ($a) use ($do) { return $a['do'] == $do; })); };
  $ids = function ($list) { $x = array_map(function ($a) { return (int) $a['l_id']; }, $list); sort($x); return $x; };

  $r1 = $letter('R-ATReview', 'Recommending Review', 'Review [FirstName]', '<p>To review, please click on this link - https://zzqtest.invalid/r-review/[RAuth]</p>',
    'Please click on this link - https://zzqtest.invalid/r-review/[RAuth]');
  $a1 = $letter('A-ATReview', 'Area Teacher Review', 'Review', '<p>Link: <a href="https://zzqtest.invalid/a-review/[AAuth]">https://zzqtest.invalid/a-review/[AAuth]</a></p>',
    'Link - https://zzqtest.invalid/a-review/[AAuth]');
  $r2 = $letter('R-ATReview', 'km Recommending AT Review', 'Review', '<p>To review - [ReviewLink]</p>', 'Click - http://zzqother.invalid/old/review-lc.php?t=r&authcode=[RAuth]');
  $ok = $letter('A-ATReview', 'Area Teacher Review 2', 'Review', '<p>To review - [ReviewLink]</p>', '');
  $bare = $letter('R-ATReview', 'Odd review', 'Review', '<p>[ReviewLink]</p><p>Your code: [RAuth]</p>', '');
  $cross = $letter('R-ATReview', 'Cross review', 'Review', '<p>[ReviewLink]</p><p>Area: https://zzqtest.invalid/a-review/[AAuth]</p>', '');
  $del = $letter('A-ATReview', 'Old area review', 'Review', '<p>https://zzqtest.invalid/a-review/[AAuth]</p>', '', 1);
  $other = $letter('Received', 'Received letter', 'Hello', '<p>See [ReviewLink] and https://zzqtest.invalid/r-review/[RAuth]</p>', '');
  $field = (int) db_insert('dh_letter_fields')->fields(array('lf_center' => $cen, 'lf_name' => 'Zzqtest Link', 'lf_value' => 'https://zzqtest.invalid/r-review/[RAuth]',
    'lf_deleted' => 0, 'lf_updated_by' => 0))->execute();
  // ordinary letters and fields (letters, brackets and other merge fields, but no review field or link): never reported
  $plain = $letter('Confirmed', 'Confirmed letter', 'Dear [FirstName]', '<p>Your course [CourseName] (Room A) is confirmed. Rules: [Footer]</p>', 'Confirmed [FirstName]');
  db_insert('dh_letter_fields')->fields(array('lf_center' => $cen, 'lf_name' => 'Zzqtest Plain', 'lf_value' => 'Reach us at [CentrePhone] (Reception)',
    'lf_deleted' => 0, 'lf_updated_by' => 0))->execute();
  $before = array();
  foreach (array($r1, $a1, $r2, $ok, $bare, $cross, $del, $other) as $id) $before[$id] = $get($id);

  $plan = dh_lc_links_fix_plan(array($cen));
  t_eq($ids($acts($plan, 'fix')), $ids(array(array('l_id' => $r1), array('l_id' => $a1), array('l_id' => $r2), array('l_id' => $del))),
    'F1 to fix: the review letters with a typed link ending in their own code (text, SMS, other address, a deleted one)');
  $fix = array(); foreach ($acts($plan, 'fix') as $a) $fix[$a['l_id']] = $a;
  t_eq(array($fix[$r1]['parts'], $fix[$a1]['parts'], $fix[$r2]['parts']), array(array('body', 'sms'), array('body', 'sms'), array('sms')), 'F2 ... and which parts change');
  t_eq($fix[$r2]['hosts'], array('zzqother.invalid'), 'F3 ... the address hosts it replaces are listed (for the dry run)');
  t_eq($ids($acts($plan, 'left')), $ids(array(array('l_id' => $bare), array('l_id' => $cross))),
    'F4 reported, not changed: a bare raw code, and the other step\'s link inside a review letter');
  t_eq($ids($acts($plan, 'other')), array($other), 'F5 reported, not changed: a letter that is not a review letter but holds a review field or link');
  t_eq(array_map(function ($a) { return (int) $a['lf_id']; }, $acts($plan, 'field')), array($field), 'F6 reported: a centre letter field with a review field or link');
  t_ok(!in_array($ok, $ids(array_filter($plan, function ($a) { return isset($a['l_id']); }))), 'F7 a review letter that has only [ReviewLink]: nothing to do');

  $backup = dh_lc_links_fix_apply($plan, 15);
  $x = $get($r1);
  t_eq(array($x['s'], $x['b'], $x['m'], (int) $x['u']), array('Review [FirstName]', '<p>To review, please click on this link - [ReviewLink]</p>', 'Please click on this link - [ReviewLink]', 15),
    'F8 applied: the typed links are now [ReviewLink], written as System');
  t_eq($get($a1)['b'], '<p>Link: <a href="[ReviewLink]">[ReviewLink]</a></p>', 'F9 ... a link in an <a> tag: both the address and the visible text');
  t_eq(array($get($r2)['b'], $get($r2)['m']), array('<p>To review - [ReviewLink]</p>', 'Click - [ReviewLink]'), 'F10 ... another address ending in the code: replaced too');
  t_eq($get($del)['b'], '<p>[ReviewLink]</p>', 'F11 ... the deleted letter too (it could be restored)');
  t_eq(array($get($bare), $get($cross), $get($other), $get($ok)), array($before[$bare], $before[$cross], $before[$other], $before[$ok]), 'F12 the reported letters and the clean one are unchanged');
  t_ok((int) db_query("select count(*) from dh_letter_log where ll_record = :l and ll_user = 15", array(':l' => $r1))->fetchField() >= 1, 'F13 the Letter Change Log has the change');
  t_eq($ids($acts(dh_lc_links_fix_plan(array($cen)), 'fix')), array(), 'F14 a second run finds nothing to fix');
  t_eq(count($backup), 4, 'F15 the backup holds the 4 changed letters');

  // undo: back to the old text, except a letter changed since
  db_update('dh_letter')->fields(array('l_sms' => 'changed by hand'))->condition('l_id', $a1)->execute();
  $u = dh_lc_links_fix_undo($backup, 15);
  t_eq(array($u['back'], $u['kept']), array(3, 1), 'F16 undo: 3 letters back, 1 kept because it changed since');
  t_eq(array($get($r1)['b'], $get($r1)['m'], $get($r2)['m'], $get($del)['b']), array($before[$r1]['b'], $before[$r1]['m'], $before[$r2]['m'], $before[$del]['b']), 'F17 ... with their old text');
  t_eq($get($a1)['m'], 'changed by hand', 'F18 ... and the changed one left alone');
});
t_done();
