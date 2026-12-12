<?php
/**
 * One-time: make the letters and letter fields of one centre ($to) a copy of another centre's ($from) (owner,
 * 12 Dec 2026: Dhamma Khetta 2 gets all of Dhamma Khetta's letters; its own starter letters are deleted).
 * Letters: every letter of $to is deleted, then every letter of $from (active and inactive) is copied, as it is
 * (status, course type, name, subject, text, SMS, attachment file, inactive), added by $uid.
 * Fields: a field of $to with a name $from has takes $from's text (and is removed when it is removed at $from);
 * a field only $to has is removed (lf_deleted = 1, as Manage Fields does); an active field only $from has is added.
 * One transaction. The Letter Change Log triggers record every delete, copy and field change.
 * The undo puts back $to's own letters (same ids, every column) and fields, from the backup.
 * One-time code: the site itself does not load this file; deploy/2026-12-12-khetta-letters-copy.php and
 * tests/test-letters-copy.php do.
 */

/* Throws when the copy may not run: the template centre 0, the same centre twice, a centre that does not exist, or an
   old centre without any active letter. */
function dh_letters_copy_check($from, $to)
{
	$from = (int) $from;
	$to = (int) $to;
	if ($from <= 0 || $to <= 0)
		throw new Exception('The template centre 0 is never copied from or to.');
	if ($from == $to)
		throw new Exception('Both centres are the same centre.');
	foreach (array($from, $to) as $c)
		if (!db_query("select 1 from dh_center where c_id = :c", array(':c' => $c))->fetchField())
			throw new Exception("There is no centre $c.");
	if (!db_query("select 1 from dh_letter where l_center = :c and l_deleted = 0 limit 1", array(':c' => $from))->fetchField())
		throw new Exception("Centre $from has no active letter, so there is nothing to copy.");
}

/* The letters of $centre (whole rows, by id) and its fields (whole rows, by id). $lock: lock them until the
   transaction ends. */
function _dh_letters_copy_rows($centre, $lock = FALSE)
{
	$for = $lock ? ' for update' : '';
	return array(
		db_query("select * from dh_letter where l_center = :c order by l_id$for", array(':c' => (int) $centre))->fetchAll(PDO::FETCH_ASSOC),
		db_query("select * from dh_letter_fields where lf_center = :c order by lf_id$for", array(':c' => (int) $centre))->fetchAll(PDO::FETCH_ASSOC),
	);
}

/* One letter as text, without id, centre, owners or dates: equal text = an equal letter. */
function _dh_letters_copy_sig($r)
{
	return json_encode(array($r['l_event'], (int) $r['l_course_type'], $r['l_name'], $r['l_subject'], $r['l_body'], (string) $r['l_sms'],
		(string) $r['l_attachment'], (int) $r['l_deleted']));
}

/* The fields of $from by name (an active one first when a name is there twice). */
function _dh_letters_copy_source_fields($from_fields)
{
	usort($from_fields, function ($x, $y) { return ((int) $x['lf_deleted'] - (int) $y['lf_deleted']) ?: ((int) $x['lf_id'] - (int) $y['lf_id']); });
	$by = array();
	foreach ($from_fields as $f)
		if (!isset($by[$f['lf_name']]))
			$by[$f['lf_name']] = $f;
	return $by;
}

/* What the fields of $to must become: array('update' => array(lf_id => array(value, deleted)), 'add' => the $from rows
   to add, 'same' => how many are already right). */
function _dh_letters_copy_field_plan($from_fields, $to_fields)
{
	$src = _dh_letters_copy_source_fields($from_fields);
	$update = array();
	$same = 0;
	$have = array();
	foreach ($to_fields as $f)
	{
		$have[$f['lf_name']] = TRUE;
		$want = isset($src[$f['lf_name']]) ? array($src[$f['lf_name']]['lf_value'], (int) $src[$f['lf_name']]['lf_deleted']) : array($f['lf_value'], 1);
		if ((string) $f['lf_value'] === (string) $want[0] && (int) $f['lf_deleted'] === $want[1])
			$same++;
		else
			$update[(int) $f['lf_id']] = $want;
	}
	$add = array();
	foreach ($src as $name => $f)
		if (!isset($have[$name]) && !(int) $f['lf_deleted'])
			$add[] = $f;
	return array('update' => $update, 'add' => $add, 'same' => $same);
}

/**
 * The dry run: what the copy would do. array('delete' => $to's letter ids, 'copy' => $from's letter ids,
 * 'copy_active', 'copy_inactive', 'attachments', 'field_update' => lf ids changed, 'field_add' => $from lf ids
 * added, 'field_remove' => lf ids removed (only $to has them), 'field_same', 'same' => TRUE when $to already is a copy).
 */
function dh_letters_copy_plan($from, $to)
{
	dh_letters_copy_check($from, $to);
	list($fl, $ff) = _dh_letters_copy_rows($from);
	list($tl, $tf) = _dh_letters_copy_rows($to);
	$fp = _dh_letters_copy_field_plan($ff, $tf);
	$src = _dh_letters_copy_source_fields($ff);
	$changed = $removed = array();
	foreach ($fp['update'] as $id => $want)
	{
		$name = '';
		foreach ($tf as $f)
			if ((int) $f['lf_id'] === $id)
				$name = $f['lf_name'];
		if (isset($src[$name]))
			$changed[] = $id;
		else
			$removed[] = $id;
	}
	$a = array_map('_dh_letters_copy_sig', $fl);
	$b = array_map('_dh_letters_copy_sig', $tl);
	sort($a);
	sort($b);
	return array(
		'delete' => array_map(function ($r) { return (int) $r['l_id']; }, $tl),
		'copy' => array_map(function ($r) { return (int) $r['l_id']; }, $fl),
		'copy_active' => count(array_filter($fl, function ($r) { return !(int) $r['l_deleted']; })),
		'copy_inactive' => count(array_filter($fl, function ($r) { return (int) $r['l_deleted']; })),
		'attachments' => count(array_filter($fl, function ($r) { return trim((string) $r['l_attachment']) !== ''; })),
		'field_update' => $changed,
		'field_add' => array_map(function ($r) { return (int) $r['lf_id']; }, $fp['add']),
		'field_remove' => $removed,
		'field_same' => $fp['same'],
		'same' => ($a === $b && !$fp['update'] && !$fp['add']),
	);
}

/* The backup, taken before the copy: array('from', 'to', 'letters' => $to's letters, 'fields' => $to's fields),
   whole rows. */
function dh_letters_copy_snapshot($from, $to)
{
	dh_letters_copy_check($from, $to);
	list($l, $f) = _dh_letters_copy_rows($to);
	return array('from' => (int) $from, 'to' => (int) $to, 'letters' => $l, 'fields' => $f);
}

/* The backup as JSON for the backup file. Throws when the text cannot be written as JSON (then nothing is done). */
function dh_letters_copy_encode($data)
{
	$json = json_encode($data, JSON_UNESCAPED_UNICODE | JSON_UNESCAPED_SLASHES | JSON_PRETTY_PRINT);
	if ($json === FALSE)
		throw new Exception('The backup could not be written as JSON (' . json_last_error_msg() . ').');
	return $json;
}

/**
 * The copy, as $uid, in one transaction, from the backup $snap (dh_letters_copy_snapshot). Refuses (throws, nothing
 * changed) when $to's letters or fields changed after the backup was taken. Returns array('at', 'uid',
 * 'letters_deleted', 'letters_added' => new ids, 'fields_added' => array(lf_id => array(value, deleted)),
 * 'fields_changed' => array(lf_id => array(value, deleted))): what the undo checks and takes back.
 */
function dh_letters_copy_apply($snap, $uid)
{
	$from = (int) $snap['from'];
	$to = (int) $snap['to'];
	$uid = (int) $uid;
	dh_letters_copy_check($from, $to);
	$now = date('Y-m-d H:i:s');
	$res = array('at' => $now, 'uid' => $uid, 'letters_deleted' => 0, 'letters_added' => array(), 'fields_added' => array(), 'fields_changed' => array());
	$txn = db_transaction();
	try
	{
		list($tl, $tf) = _dh_letters_copy_rows($to, TRUE);
		if ($tl != $snap['letters'] || $tf != $snap['fields'])
			throw new Exception("The letters or fields of centre $to changed since the backup was taken. Nothing was changed; run it again.");
		list($fl, $ff) = _dh_letters_copy_rows($from);
		if ($tl)
			$res['letters_deleted'] = (int) db_delete('dh_letter')->condition('l_center', $to)
				->condition('l_id', array_map(function ($r) { return (int) $r['l_id']; }, $tl), 'IN')->execute();
		foreach ($fl as $r)
			$res['letters_added'][] = (int) db_insert('dh_letter')->fields(array('l_center' => $to, 'l_event' => $r['l_event'],
				'l_course_type' => (int) $r['l_course_type'], 'l_name' => $r['l_name'], 'l_subject' => $r['l_subject'], 'l_body' => $r['l_body'],
				'l_sms' => $r['l_sms'], 'l_attachment' => $r['l_attachment'], 'l_deleted' => (int) $r['l_deleted'],
				'l_created' => $now, 'l_created_by' => $uid, 'l_updated' => $now, 'l_updated_by' => $uid))->execute();
		$fp = _dh_letters_copy_field_plan($ff, $tf);
		foreach ($fp['update'] as $id => $want)
		{
			db_update('dh_letter_fields')->fields(array('lf_value' => $want[0], 'lf_deleted' => $want[1], 'lf_updated_by' => $uid))
				->condition('lf_id', $id)->condition('lf_center', $to)->execute();
			$res['fields_changed'][$id] = $want;
		}
		foreach ($fp['add'] as $f)
		{
			$id = (int) db_insert('dh_letter_fields')->fields(array('lf_center' => $to, 'lf_name' => $f['lf_name'], 'lf_value' => $f['lf_value'],
				'lf_deleted' => 0, 'lf_updated_by' => $uid))->execute();
			$res['fields_added'][$id] = array($f['lf_value'], 0);
		}
	}
	catch (Exception $e)
	{
		$txn->rollback();
		throw $e;
	}
	return $res;
}

/**
 * The undo, as $uid, from the backup file's data ($snap + 'result' => what dh_letters_copy_apply returned): deletes
 * the copies and the added fields, puts back $to's own letters (same ids, every column) and the fields' old text.
 * Refuses (nothing done) when a copy or a copied field was changed since, or when it was undone already.
 * Returns array('ok' => bool, 'msg').
 */
function dh_letters_copy_undo($backup, $uid)
{
	$to = (int) $backup['to'];
	$res = isset($backup['result']) ? $backup['result'] : NULL;
	if (!$res || !isset($backup['letters'], $backup['fields']))
		return array('ok' => FALSE, 'msg' => 'The backup has no record of a copy. Nothing was done.');
	$added = array_map('intval', $res['letters_added']);
	$old = array_map(function ($r) { return (int) $r['l_id']; }, $backup['letters']);
	if ($old && db_query("select count(*) from dh_letter where l_id in (:ids)", array(':ids' => $old))->fetchField())
		return array('ok' => FALSE, 'msg' => 'The old letters are already there (undone before?). Nothing was done.');
	if ($added)
	{
		$same = (int) db_query("select count(*) from dh_letter where l_id in (:ids) and l_center = :c and l_updated = l_created", array(':ids' => $added, ':c' => $to))->fetchField();
		if ($same != count($added))
			return array('ok' => FALSE, 'msg' => (count($added) - $same) . ' of the ' . count($added) . ' copied letters were changed since (or removed). Nothing was done.');
	}
	$fields = $res['fields_changed'] + $res['fields_added'];
	$bad = 0;
	foreach ($fields as $id => $want)
	{
		$f = db_query("select lf_value, lf_deleted from dh_letter_fields where lf_id = :f and lf_center = :c", array(':f' => (int) $id, ':c' => $to))->fetchAssoc();
		if (!$f || (string) $f['lf_value'] !== (string) $want[0] || (int) $f['lf_deleted'] !== (int) $want[1])
			$bad++;
	}
	if ($bad)
		return array('ok' => FALSE, 'msg' => "$bad of the copied fields were changed since. Nothing was done.");
	$oldf = array();
	foreach ($backup['fields'] as $f)
		$oldf[(int) $f['lf_id']] = $f;
	$txn = db_transaction();
	try
	{
		if ($added)
			db_delete('dh_letter')->condition('l_center', $to)->condition('l_id', $added, 'IN')->execute();
		foreach ($backup['letters'] as $r)
			db_insert('dh_letter')->fields($r)->execute();
		if ($res['fields_added'])
			db_delete('dh_letter_fields')->condition('lf_center', $to)->condition('lf_id', array_map('intval', array_keys($res['fields_added'])), 'IN')->execute();
		foreach (array_keys($res['fields_changed']) as $id)
			db_update('dh_letter_fields')->fields(array('lf_value' => $oldf[(int) $id]['lf_value'], 'lf_deleted' => (int) $oldf[(int) $id]['lf_deleted'], 'lf_updated_by' => (int) $uid))
				->condition('lf_id', (int) $id)->condition('lf_center', $to)->execute();
	}
	catch (Exception $e)
	{
		$txn->rollback();
		return array('ok' => FALSE, 'msg' => 'Failed: ' . $e->getMessage() . ' Nothing was done.');
	}
	return array('ok' => TRUE, 'msg' => 'Undone: ' . count($added) . ' copies deleted, ' . count($backup['letters']) . ' letters put back, '
		. count($res['fields_added']) . ' added fields deleted, ' . count($res['fields_changed']) . ' fields put back.');
}
