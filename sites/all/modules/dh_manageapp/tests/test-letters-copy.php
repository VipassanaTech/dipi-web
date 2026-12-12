<?php
// One-time: make one centre's letters and letter fields a copy of another centre's (owner, 12 Dec 2026:
// Dhamma Khetta 2 gets Dhamma Khetta's letters; its own starter letters are deleted). inc/letters-copy.inc.
// Made-up centres, rolled back.
// Run from the Drupal root: php7.4 sites/all/modules/dh_manageapp/tests/test-letters-copy.php
require __DIR__ . '/lib.php';
require_once __DIR__ . '/../inc/letters-copy.inc';

function tl_letter($centre, $name, $over = array()) {
  $now = date('Y-m-d H:i:s', time() - 3600);
  return (int) db_insert('dh_letter')->fields(array_merge(array('l_center' => $centre, 'l_event' => 'Custom', 'l_course_type' => 0,
    'l_name' => $name, 'l_subject' => "$name subject", 'l_body' => "<p>$name body</p>", 'l_sms' => "$name sms", 'l_attachment' => NULL, 'l_deleted' => 0,
    'l_created' => $now, 'l_created_by' => 0, 'l_updated' => $now, 'l_updated_by' => 0), $over))->execute();
}
function tl_field($centre, $name, $value, $deleted = 0) {
  return (int) db_insert('dh_letter_fields')->fields(array('lf_center' => $centre, 'lf_name' => $name, 'lf_value' => $value, 'lf_deleted' => $deleted))->execute();
}
// What a centre's letters say, without ids, owners or dates: one line per letter, sorted.
function tl_sig($centre) {
  $out = array();
  foreach (db_query("select l_event, l_course_type, l_name, l_subject, l_body, l_sms, l_attachment, l_deleted from dh_letter where l_center = :c", array(':c' => $centre))->fetchAll(PDO::FETCH_ASSOC) as $r) {
    $r['l_attachment'] = (string) $r['l_attachment'];
    $r['l_sms'] = (string) $r['l_sms'];
    $out[] = json_encode(array_values($r));
  }
  sort($out);
  return $out;
}
function tl_rows($table, $col, $centre) {
  return db_query("select * from $table where $col = :c order by 1", array(':c' => $centre))->fetchAll(PDO::FETCH_ASSOC);
}
function tl_fields($centre) {
  return db_query("select lf_name, concat(lf_deleted, ':', lf_value) v from dh_letter_fields where lf_center = :c order by lf_name, lf_id", array(':c' => $centre))->fetchAllKeyed();
}

t_in_txn(function () {
  $SYS = dh_system_uid();
  $a = t_make_centre();   // the old centre: its letters are the ones to copy
  $b = t_make_centre();   // the new centre: starter letters, to be replaced
  $c = t_make_centre();   // another centre: never touched
  $ab = array(
    tl_letter($a, 'Received Common', array('l_event' => 'Received', 'l_subject' => 'Thank you ✓ धम्म', 'l_body' => "<p>Line 1</p>\n<p>[Footer]</p>")),
    tl_letter($a, 'Confirmed 10 Day', array('l_event' => 'Confirmed', 'l_course_type' => 11, 'l_attachment' => "private:///letters/$a/Confirmed-map.pdf")),
    tl_letter($a, 'Long Course Eligibility', array('l_event' => 'Clarification')),
    tl_letter($a, 'Long Course Eligibility', array('l_event' => 'Clarification', 'l_body' => '<p>second one</p>')),
    tl_letter($a, 'Old Cancelled', array('l_event' => 'Cancelled', 'l_deleted' => 1, 'l_sms' => NULL)),
    tl_letter($a, 'Area AT Approved', array('l_event' => DH_LETTER_LC_AUTO_STATUS)),
  );
  $bb = array(
    tl_letter($b, 'Received Common', array('l_event' => 'Received', 'l_body' => '<p>starter text, changed by hand</p>')),
    tl_letter($b, 'Starter Waitlist', array('l_event' => 'WaitList')),
    tl_letter($b, 'Area AT Approved', array('l_event' => DH_LETTER_LC_AUTO_STATUS, 'l_body' => '<p>starter LC</p>')),
  );
  $cc = tl_letter($c, 'Other centre letter');
  tl_field($a, 'Footer', 'Khetta footer ✓');
  tl_field($a, 'VRI', 'Khetta VRI');
  tl_field($a, 'VIMC', 'only at the old centre');
  tl_field($a, 'Resources', 'removed at the old centre', 1);
  tl_field($a, 'Same', 'same text');
  $bf_footer = tl_field($b, 'Footer', 'Starter footer');
  $bf_vri = tl_field($b, 'VRI', 'Starter VRI');
  $bf_day = tl_field($b, 'Day-STP-9', 'starter day');
  $bf_same = tl_field($b, 'Same', 'same text');
  $bf_res = tl_field($b, 'Resources', 'starter resources');
  tl_field($c, 'Footer', 'other footer');
  $a_letters = tl_rows('dh_letter', 'l_center', $a);
  $a_fields = tl_rows('dh_letter_fields', 'lf_center', $a);
  $c_before = array(tl_rows('dh_letter', 'l_center', $c), tl_rows('dh_letter_fields', 'lf_center', $c));
  $t_before = array(tl_sig(0), tl_fields(0));

  // checks
  $err = function ($from, $to) { try { dh_letters_copy_check($from, $to); return ''; } catch (Exception $e) { return $e->getMessage(); } };
  t_ok(strpos($err(0, $b), 'template') !== FALSE && strpos($err($a, 0), 'template') !== FALSE, 'the template centre 0 is refused on either side');
  t_ok(strpos($err($a, $a), 'same centre') !== FALSE, 'the same centre on both sides is refused');
  $none = (int) db_query("select max(c_id) from dh_center")->fetchField() + 1000;
  t_ok(strpos($err($a, $none), "no centre $none") !== FALSE, 'a centre that does not exist is refused');
  t_eq($err($a, $b), '', 'two real centres pass the check');
  $empty = t_make_centre();
  t_ok(strpos($err($empty, $b), 'no active letter') !== FALSE, 'an old centre without letters is refused (nothing to copy)');

  // the plan
  $p = dh_letters_copy_plan($a, $b);
  t_eq(array(count($p['delete']), count($p['copy']), $p['copy_active'], $p['copy_inactive'], $p['attachments']), array(3, 6, 5, 1, 1), 'plan: delete the 3 starter letters, copy all 6 (5 active, 1 inactive, 1 with an attachment)');
  t_eq($p['delete'], $bb, 'plan: exactly the new centre\'s own letters are deleted');
  t_eq(array(count($p['field_update']), count($p['field_add']), count($p['field_remove']), $p['field_same']), array(3, 1, 1, 1),
    'plan fields: Footer + VRI take the old centre\'s text, Resources is removed like at the old centre; VIMC added; Day-STP-9 removed; Same unchanged');
  t_ok(!$p['same'], 'plan: not the same yet');

  // apply refuses when the new centre changed after the backup was taken
  $snap = dh_letters_copy_snapshot($a, $b);
  t_eq(count($snap['letters']) . '/' . count($snap['fields']), '3/5', 'the backup holds the new centre\'s 3 letters and 5 fields, whole rows');
  db_update('dh_letter')->fields(array('l_subject' => 'edited meanwhile'))->condition('l_id', $bb[1])->execute();
  $msg = ''; try { dh_letters_copy_apply($snap, $SYS); } catch (Exception $e) { $msg = $e->getMessage(); }
  t_ok(strpos($msg, 'changed since the backup') !== FALSE, 'apply refuses when a letter of the new centre changed after the backup');
  t_eq(count(tl_rows('dh_letter', 'l_center', $b)), 3, '... and nothing was changed');
  db_update('dh_letter')->fields(array('l_subject' => 'Starter Waitlist subject'))->condition('l_id', $bb[1])->execute();
  db_update('dh_letter_fields')->fields(array('lf_value' => 'x'))->condition('lf_id', $bf_vri)->execute();
  $msg = ''; try { dh_letters_copy_apply($snap, $SYS); } catch (Exception $e) { $msg = $e->getMessage(); }
  t_ok(strpos($msg, 'changed since the backup') !== FALSE, 'apply refuses when a field of the new centre changed after the backup');
  db_update('dh_letter_fields')->fields(array('lf_value' => 'Starter VRI'))->condition('lf_id', $bf_vri)->execute();

  // apply
  $snap = dh_letters_copy_snapshot($a, $b);
  $log0 = (int) db_query("select ifnull(max(ll_id), 0) from dh_letter_log")->fetchField();
  $res = dh_letters_copy_apply($snap, $SYS);
  t_eq(tl_sig($b), tl_sig($a), 'the new centre\'s letters are now exactly the old centre\'s: status, course type, name, subject, text, SMS, attachment, inactive');
  t_eq((int) db_query("select count(*) from dh_letter where l_id in (:ids)", array(':ids' => $bb))->fetchField(), 0, 'its own starter letters are gone');
  t_eq($res['letters_deleted'], 3, 'result: 3 deleted');
  t_eq(count($res['letters_added']), 6, 'result: 6 added');
  $new = db_query("select l_center, l_created_by, l_updated_by, l_created = l_updated same_time from dh_letter where l_id in (:ids)", array(':ids' => $res['letters_added']))->fetchAll(PDO::FETCH_ASSOC);
  t_ok(count(array_filter($new, function ($r) use ($b, $SYS) { return $r['l_center'] == $b && $r['l_created_by'] == $SYS && $r['l_updated_by'] == $SYS && $r['same_time']; })) == 6, 'the copies belong to the new centre, added by System');
  t_eq(db_query("select l_attachment from dh_letter where l_center = :c and l_name = 'Confirmed 10 Day'", array(':c' => $b))->fetchField(), "private:///letters/$a/Confirmed-map.pdf", 'the attachment points to the same file');
  t_eq(dh_letter_by_name($b, 'Area AT Approved') > 0 && db_query("select l_body from dh_letter where l_id = :l", array(':l' => dh_letter_by_name($b, 'Area AT Approved')))->fetchField() === '<p>Area AT Approved body</p>', TRUE, 'the LC letter is the old centre\'s one and the LC process finds it by name');
  t_eq(tl_rows('dh_letter', 'l_center', $a), $a_letters, 'the old centre\'s letters are untouched');
  t_eq(tl_rows('dh_letter_fields', 'lf_center', $a), $a_fields, 'the old centre\'s fields are untouched');
  t_eq(array(tl_rows('dh_letter', 'l_center', $c), tl_rows('dh_letter_fields', 'lf_center', $c)), $c_before, 'another centre is untouched');
  t_eq(array(tl_sig(0), tl_fields(0)), $t_before, 'the template centre 0 is untouched');
  t_eq(tl_fields($b), array('Day-STP-9' => '1:starter day', 'Footer' => '0:Khetta footer ✓', 'Resources' => '1:removed at the old centre', 'Same' => '0:same text', 'VIMC' => '0:only at the old centre', 'VRI' => '0:Khetta VRI'),
    'fields: the old centre\'s text; the extra field removed; the missing one added; a field removed there is removed here too');
  t_eq((int) db_query("select count(*) from dh_letter_fields where lf_center = :c and lf_name = 'Footer'", array(':c' => $b))->fetchField(), 1, 'a field is changed in place, never doubled');
  t_eq(db_query("select lf_updated_by from dh_letter_fields where lf_id = :f", array(':f' => $bf_footer))->fetchField(), (string) $SYS, 'changed fields are credited to System');
  t_eq(db_query("select lf_updated_by from dh_letter_fields where lf_id = :f", array(':f' => $bf_same))->fetchField(), NULL, 'an unchanged field is left alone');
  $log = db_query("select ll_action, ll_area, count(distinct ll_record) n from dh_letter_log where ll_id > :l and ll_center = :c group by ll_action, ll_area order by 1, 2", array(':l' => $log0, ':c' => $b))->fetchAll(PDO::FETCH_ASSOC);
  $log = array_map(function ($r) { return $r['ll_area'] . ' ' . $r['ll_action'] . ' ' . $r['n']; }, $log);
  sort($log);
  t_eq($log, array('field create 1', 'field delete 2', 'field update 2', 'letter create 6', 'letter delete 3'),
    'the Letter Change Log records every deleted letter, every copy and every field change');
  t_ok(dh_letters_copy_plan($a, $b)['same'], 'a second dry run says the two centres are already the same');

  // the backup survives a JSON round trip (written to a file on the server)
  $backup = $snap + array('result' => $res);
  $json = dh_letters_copy_encode($backup);
  t_eq(json_decode($json, TRUE), $backup, 'the backup file reads back exactly (Unicode text included)');
  $backup = json_decode($json, TRUE);

  // undo refuses when the centre changed a copy since
  $one = $res['letters_added'][0];
  db_update('dh_letter')->fields(array('l_subject' => 'changed by the centre', 'l_updated' => date('Y-m-d H:i:s', time() + 60)))->condition('l_id', $one)->execute();
  $u = dh_letters_copy_undo($backup, $SYS);
  t_ok(!$u['ok'] && strpos($u['msg'], 'changed since') !== FALSE, 'undo refuses when a copied letter was changed since: ' . $u['msg']);
  t_eq((int) db_query("select count(*) from dh_letter where l_id in (:ids)", array(':ids' => $res['letters_added']))->fetchField(), 6, '... the copies are still there');
  $orig = db_query("select l_created from dh_letter where l_id = :l", array(':l' => $one))->fetchField();
  db_update('dh_letter')->fields(array('l_subject' => $a_letters[0]['l_subject'], 'l_updated' => $orig))->condition('l_id', $one)->execute();
  db_update('dh_letter_fields')->fields(array('lf_value' => 'changed by the centre'))->condition('lf_id', $bf_footer)->execute();
  $u = dh_letters_copy_undo($backup, $SYS);
  t_ok(!$u['ok'] && strpos($u['msg'], 'changed since') !== FALSE, 'undo refuses when a copied field was changed since');
  db_update('dh_letter_fields')->fields(array('lf_value' => 'Khetta footer ✓'))->condition('lf_id', $bf_footer)->execute();

  // undo
  $u = dh_letters_copy_undo($backup, $SYS);
  t_ok($u['ok'], 'undo runs: ' . $u['msg']);
  t_eq(tl_rows('dh_letter', 'l_center', $b), $snap['letters'], 'undo: the new centre\'s own letters are back, same ids, every column as before');
  t_eq(array_map(function ($r) { return array($r['lf_id'], $r['lf_name'], $r['lf_value'], $r['lf_deleted']); }, tl_rows('dh_letter_fields', 'lf_center', $b)),
    array_map(function ($r) { return array($r['lf_id'], $r['lf_name'], $r['lf_value'], $r['lf_deleted']); }, $snap['fields']), 'undo: its fields are back as before, the added one gone');
  t_eq(tl_rows('dh_letter', 'l_center', $a), $a_letters, 'undo: the old centre is still untouched');
  $u2 = dh_letters_copy_undo($backup, $SYS);
  t_ok(!$u2['ok'], 'a second undo refuses: ' . $u2['msg']);
});
t_done();
