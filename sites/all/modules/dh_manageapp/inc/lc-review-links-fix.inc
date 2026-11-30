<?php
/**
 * One-time clean-up (owner, 29 Nov 2026): a teacher's review link may be only in that teacher's own review letter, and
 * only as [ReviewLink]. The raw codes [RAuth] / [AAuth] are retired. Before the code stops filling them, every review
 * letter's typed link that ends in its own raw code - "https://.../r-review/[RAuth]" in the Recommending letter
 * (status R-ATReview), ".../a-review/[AAuth]" in the Area letter (A-ATReview) - becomes [ReviewLink], in the subject,
 * the text and the SMS, at every centre, also in deleted letters (they can be restored). Anything else that still holds
 * a review field or link is only reported, for a look by hand.
 * One-time code: the module does NOT include this file. deploy/2026-11-29-lc-review-links.php and
 * tests/test-lc-review-links-fix.php load it after the Drupal bootstrap.
 */
require_once __DIR__ . '/lc-letters-fix.inc';   // _dh_lc_fix_link_re(): one typed address ending at a token

/* A review letter part with its typed own-code links as [ReviewLink]. Returns array(new text, how many, hosts). */
function dh_lc_links_fix_text($text, $event)
{
	$tok = $event == 'A-ATReview' ? '[AAuth]' : '[RAuth]';
	$hosts = array();
	$new = preg_replace_callback(_dh_lc_fix_link_re($tok), function ($m) use (&$hosts) {
		$h = parse_url($m[0], PHP_URL_HOST);
		$h = is_string($h) && $h !== '' ? preg_replace('~[^\x21-\x7e]~', '?', strtolower($h)) : '?';
		if (!in_array($h, $hosts))
			$hosts[] = $h;
		return '[ReviewLink]';
	}, (string) $text, -1, $count);
	return array($new, $count, $hosts);
}

/* What the clean-up would do for $centres (NULL: every centre, the template 0 included), as a list:
     fix    a review letter with typed own-code links (l_id, centre, event, name, deleted, parts, hosts)
     left   a review letter that would still hold [RAuth] / [AAuth] afterwards - bare, or the other step's (tokens)
     other  a letter that is not a review letter but holds a review field or link
     field  a centre letter field (not deleted) that holds a review field or link (lf_id, centre, name)
   Only 'fix' is changed by dh_lc_links_fix_apply(). */
function dh_lc_links_fix_plan($centres = NULL)
{
	// Plain LIKE matches (square brackets mean nothing to LIKE): a review field, or a review page address.
	$any = function ($col) {
		return '(' . implode(' or ', array_map(function ($s) use ($col) { return "$col like '%$s%'"; },
			array('[ReviewLink]', '[RAuth]', '[AAuth]', 'r-review', 'a-review', 'review-lc'))) . ')';
	};
	$where = $centres === NULL ? '' : ' and l_center in (:c)';
	$args = $centres === NULL ? array() : array(':c' => array_map('intval', $centres));
	$plan = array();
	foreach (db_query("select l_id, l_center, l_event, l_name, l_deleted, l_subject, l_body, l_sms from dh_letter
		where " . $any("concat(ifnull(l_subject, ''), ifnull(l_body, ''), ifnull(l_sms, ''))") . " $where order by l_center, l_id", $args) as $l)
	{
		$base = array('l_id' => (int) $l->l_id, 'centre' => (int) $l->l_center, 'event' => $l->l_event, 'name' => $l->l_name, 'deleted' => (int) $l->l_deleted);
		if (!in_array($l->l_event, array('R-ATReview', 'A-ATReview')))
		{
			$plan[] = array('do' => 'other') + $base;
			continue;
		}
		$parts = array(); $hosts = array(); $after = '';
		foreach (array('subject' => $l->l_subject, 'body' => $l->l_body, 'sms' => $l->l_sms) as $part => $text)
		{
			list($new, $n, $h) = dh_lc_links_fix_text($text, $l->l_event);
			if ($n)
			{
				$parts[] = $part;
				$hosts = array_values(array_unique(array_merge($hosts, $h)));
			}
			$after .= $new;
		}
		if ($parts)
			$plan[] = array('do' => 'fix', 'parts' => $parts, 'hosts' => $hosts) + $base;
		$tokens = array_values(array_filter(array('[RAuth]', '[AAuth]'), function ($t) use ($after) { return strpos($after, $t) !== FALSE; }));
		if ($tokens)
			$plan[] = array('do' => 'left', 'tokens' => $tokens) + $base;
	}
	$fwhere = $centres === NULL ? '' : ' and lf_center in (:c)';
	foreach (db_query("select lf_id, lf_center, lf_name from dh_letter_fields where lf_deleted = 0 and " . $any('lf_value') . " $fwhere order by lf_center, lf_id", $args) as $f)
		$plan[] = array('do' => 'field', 'lf_id' => (int) $f->lf_id, 'centre' => (int) $f->lf_center, 'name' => $f->lf_name);
	return $plan;
}

/* Make the 'fix' changes as $uid (the Letter Change Log records them). Each letter is read again and changed only where
   it still has typed own-code links. Returns the backup: l_id => array('before' => texts, 'after' => texts). */
function dh_lc_links_fix_apply($plan, $uid)
{
	$backup = array();
	$now = date('Y-m-d H:i:s');
	foreach ($plan as $a)
	{
		if ($a['do'] != 'fix')
			continue;
		$l = db_query("select l_event, l_subject, l_body, l_sms from dh_letter where l_id = :l", array(':l' => $a['l_id']))->fetchAssoc();
		if (!$l || !in_array($l['l_event'], array('R-ATReview', 'A-ATReview')))
			continue;
		$before = array('l_subject' => $l['l_subject'], 'l_body' => $l['l_body'], 'l_sms' => $l['l_sms']);
		$after = array();
		$changed = 0;
		foreach ($before as $k => $text)
		{
			list($after[$k], $n) = dh_lc_links_fix_text($text, $l['l_event']);
			if ($text === NULL && $n == 0)
				$after[$k] = NULL;
			$changed += $n;
		}
		if (!$changed)
			continue;
		db_update('dh_letter')->fields($after + array('l_updated' => $now, 'l_updated_by' => (int) $uid))->condition('l_id', $a['l_id'])->execute();
		$backup[$a['l_id']] = array('before' => $before, 'after' => $after);
	}
	return $backup;
}

/* Put back the texts from a dh_lc_links_fix_apply() backup, as $uid - except a letter changed since (kept).
   Returns array('back' => n, 'kept' => n). */
function dh_lc_links_fix_undo($backup, $uid)
{
	$n = array('back' => 0, 'kept' => 0);
	$now = date('Y-m-d H:i:s');
	foreach ($backup as $id => $b)
	{
		$cur = db_query("select l_subject, l_body, l_sms from dh_letter where l_id = :l", array(':l' => (int) $id))->fetchAssoc();
		if (!$cur || $cur !== $b['after'])
		{
			$n['kept']++;
			continue;
		}
		db_update('dh_letter')->fields($b['before'] + array('l_updated' => $now, 'l_updated_by' => (int) $uid))->condition('l_id', (int) $id)->execute();
		$n['back']++;
	}
	return $n;
}
