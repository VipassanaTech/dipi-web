<?php
/**
 * Login code for new devices (23 Dec 2026).
 *
 * A person who logs in on the website from a computer or phone DIPI does not know yet gets a 6-digit code by email, and DIPI opens only after the code is typed. A confirmed device is
 * remembered until it is removed (cookie DIPIDEV, renewed at every login; only its sha256 is stored, in dh_login_device).
 * Each person sees and removes their own devices on the "Known devices" tab of their account page (administrators: anyone's);
 * removing a device ends that account's other logins, and a password change removes all other devices. The login itself still
 * happens as before; until the code is typed, dh_login_code_gate() (run first in hook_init) lets that session see
 * only the code page and "Log out", and refuses app/API calls.
 *
 * Not asked: server accounts (roles in dh_login_code_exempt_roles) logging in from their own server's address
 * (dh_login_code_exempt_ips), and - in this first step - the Dipi App / API logins. An app login gets a session
 * that works only for app calls, so a stolen password cannot reach the website through an app door.
 * Password-reset links also get the code, so a reset link alone never opens DIPI; after the code DIPI goes on to the
 * new-password page.
 * Email can be slow, and people log in again or press "Send a new code" before it comes: the code from any of the
 * last 3 emails of the last 15 minutes works (keyed hashes in dh_login_code_sent; all removed once one is used).
 * AT Vipassana app (dh_login_code_atapp(), called by dipi_api check-cred; switch dh_login_code_atapp, default 0 = off): a phone
 * DIPI does not know gets the same emailed code; the right code hands the app a device token for that phone (kept in
 * dh_login_device with ld_kind 'app', shown on Known devices; browsers are 'web', and a token of one kind never works as
 * the other). Same code table and limits as the website.
 * Requests sent at the same moment: one request per account at a time decides and records a code email (lock
 * dh_login_code_send_<uid>), and a code works once (only the request that removes its row gets in).
 *
 * Settings (Drupal variables): dh_login_code_enabled (default 0 = off), dh_login_code_exempt_roles,
 * dh_login_code_exempt_ips, dh_login_code_minutes (15), dh_login_code_trust_days (0 = no end date), dh_login_code_atapp (0).
 * Tables: deploy/2026-12-23-login-code-schema.sql, deploy/2026-12-23-login-code-sent-schema.sql, deploy/2026-12-23-login-device-kind.sql. Tests: tests/test-login-code.php, tests/test-atapp-login-code.php.
 */

define('DH_LC_COOKIE', 'DIPIDEV');
define('DH_LC_MAX_TRIES', 5);          // wrong codes for one emailed code, then the login ends
define('DH_LC_SENDS_PER_HOUR', 10);    // codes emailed per account per hour
define('DH_LC_VALID_CODES', 3);        // how many of the newest codes (of the last 15 minutes) work
define('DH_LC_TRIES_PER_HOUR', 10);    // codes typed per account per hour, across logins (counted before checking)
define('DH_LC_TRIES_PER_DAY', 20);     // codes typed per account per 24 hours
define('DH_LC_APP_AGENT', 'AT Vipassana app - ');   // start of ld_agent for a phone remembered by the AT app

function dh_login_code_enabled()
{
	return (bool) variable_get('dh_login_code_enabled', 0);
}

/* Which door a login (or a request) came through: 'reset' (emailed password-reset link), 'app' or 'web'.
   App doors: the Dipi App (dcv/) and the Services API addresses (table services_endpoint on prod, Dec 2026:
   api, mitra, zeroday, sms, ivr). A new API address must be added here. */
function dh_login_code_channel($path)
{
	$path = (string) $path;
	if (strpos($path, 'user/reset/') === 0)
		return 'reset';
	if (preg_match('#^(dcv|api|mitra|zeroday|sms|ivr|services)(/|$)#', $path))
		return 'app';
	return 'web';
}

/* Server accounts that other systems use to talk to DIPI: no code, but only when they log in from one of their own
   servers' addresses (variable dh_login_code_exempt_ips, set on the server; empty = no account skips the code). */
function dh_login_code_exempt($account)
{
	$roles = variable_get('dh_login_code_exempt_roles', array('API Pala', 'API Schedule', 'APP API', 'Mitra'));
	$ips = variable_get('dh_login_code_exempt_ips', array());
	return !empty($account->roles) && array_intersect((array) $account->roles, (array) $roles)
		&& in_array(ip_address(), (array) $ips, TRUE);
}

/* hook_user_login: decide whether this login has to wait for an emailed code. Returns what happened. */
function dh_login_code_on_login($account, $path)
{
	if (!dh_login_code_enabled())
		return 'off';
	unset($_SESSION['dh_login_code_app']);
	$channel = dh_login_code_channel($path);
	if (dh_login_code_exempt($account))
		$result = 'exempt';
	elseif ($channel == 'app')
	{
		// No code for apps yet, but this session works only for app calls: a stolen password cannot be used through
		// an app door to reach the website without the code.
		$_SESSION['dh_login_code_app'] = (int) $account->uid;
		$result = 'app-open';
	}
	elseif (dh_login_code_trusted($account->uid, dh_login_code_device_token()))
		$result = 'trusted';
	if (isset($result))
	{
		unset($_SESSION['dh_login_code']);
		return $result;
	}
	// One login can pass through user_login_finalize() twice (AT Portal first login): send one code, not two.
	$p = isset($_SESSION['dh_login_code']) ? $_SESSION['dh_login_code'] : NULL;
	if ($p && (int) $p['uid'] === (int) $account->uid && $p['status'] == 'sent' && $p['sent'] >= REQUEST_TIME - 30)
		return 'sent';
	return dh_login_code_start($account);
}

/* Email a new code and make this session wait for it. Returns 'sent', 'mailfail', 'nomail' or 'throttled'. */
/* Email a new code to the account, if allowed (website and AT app). $about = what the email says about the login (ip/device, or
   app). $gap = seconds that must pass since the last code (0 = none). Returns status (sent | nomail | throttled | recent |
   mailfail), hash and expires. 'recent' = a code was sent less than $gap seconds ago, or another request for this account is
   sending one right now: no new email. */
function _dh_login_code_send($account, $about, $gap = 0)
{
	$uid = (int) $account->uid;
	$minutes = (int) variable_get('dh_login_code_minutes', 15);
	$r = array('status' => 'sent', 'hash' => '', 'expires' => 0);
	if (empty($account->mail) || !valid_email_address($account->mail))
	{
		$r['status'] = 'nomail';
		return $r;
	}
	// One request at a time per account decides and records a send, so requests sent at the same moment cannot pass the
	// limits together. The email itself goes out after the lock is let go.
	$lock = 'dh_login_code_send_' . $uid;
	if (!lock_acquire($lock, 10))
	{
		$r['status'] = 'recent';
		return $r;
	}
	$last = (int) db_query("select max(lcs_expires) from dh_login_code_sent where lcs_uid = :u", array(':u' => $uid))->fetchField();
	if ($gap > 0 && $last && $last - $minutes * 60 > REQUEST_TIME - $gap)
		$r['status'] = 'recent';
	elseif (!flood_is_allowed('dh_login_code_send', DH_LC_SENDS_PER_HOUR, 3600, $uid))
		$r['status'] = 'throttled';
	else
	{
		$code = sprintf('%06d', random_int(0, 999999));
		flood_register_event('dh_login_code_send', 3600, $uid);
		$r['hash'] = _dh_login_code_hash($uid, $code);
		$r['expires'] = REQUEST_TIME + $minutes * 60;
		db_delete('dh_login_code_sent')->condition('lcs_expires', REQUEST_TIME, '<')->execute();
		db_insert('dh_login_code_sent')->fields(array('lcs_uid' => $uid, 'lcs_hash' => $r['hash'], 'lcs_expires' => $r['expires']))->execute();
	}
	lock_release($lock);
	if ($r['hash'] !== '')
	{
		$message = drupal_mail('dh_manageapp', 'login_code', $account->mail, user_preferred_language($account),
			$about + array('account' => $account, 'code' => $code, 'minutes' => $minutes));
		if (empty($message['result']))
			$r['status'] = 'mailfail';
	}
	return $r;
}

function dh_login_code_start($account)
{
	$uid = (int) $account->uid;
	$old = isset($_SESSION['dh_login_code']) ? $_SESSION['dh_login_code'] : NULL;
	$same = $old && (int) $old['uid'] === $uid;
	$p = array('uid' => $uid, 'status' => 'sent', 'hash' => '', 'expires' => 0, 'tries' => 0, 'sent' => 0,
		'return' => $same ? $old['return'] : '', 'return_query' => $same ? $old['return_query'] : array());

	$s = _dh_login_code_send($account, array('ip' => ip_address(),
		'device' => dh_login_code_device_name(isset($_SERVER['HTTP_USER_AGENT']) ? $_SERVER['HTTP_USER_AGENT'] : '')));
	// 'recent': another request for this login is sending a code right now; its code works here too.
	$p['status'] = $s['status'] == 'recent' ? 'sent' : $s['status'];
	if ($s['hash'] !== '')
	{
		$p['hash'] = $s['hash'];
		$p['expires'] = $s['expires'];
		$p['sent'] = REQUEST_TIME;
		$p['stored'] = TRUE;
	}
	$_SESSION['dh_login_code'] = $p;
	watchdog('login code', 'Login code @status for user @uid.', array('@status' => $s['status'], '@uid' => $uid),
		$s['status'] == 'sent' ? WATCHDOG_INFO : WATCHDOG_WARNING);
	return $p['status'];
}

/* Keyed hash of a code: the session never holds the code itself, and without the site secret a copy of the
   session cannot be tried against all 1,000,000 codes. */
function _dh_login_code_hash($uid, $code)
{
	return hash_hmac('sha256', (string) $code, drupal_get_hash_salt() . ':login-code:' . (int) $uid);
}

/* The waiting state of the person logged in now, or NULL. */
function dh_login_code_pending()
{
	global $user;
	if (empty($_SESSION['dh_login_code']) || empty($user->uid))
		return NULL;
	$p = $_SESSION['dh_login_code'];
	return ((int) $p['uid'] === (int) $user->uid) ? $p : NULL;
}

/* Check a typed code. Returns 'ok', 'wrong', 'expired', 'locked' or 'none'. */
/* Check a typed code against the account's valid codes (lcs_id => hash, from dh_login_code_valid_codes(); 'session' => hash for
   a code kept in its session only), website and AT app: ok | wrong | too_many. */
function dh_login_code_verify($uid, $input, $hashes)
{
	// Count the try BEFORE checking it: first add it, then count. Requests sent at the same moment share one old
	// session, so the session's own count cannot stop them; the shared count can (each request counts its own row
	// and every row added before it), so no more than the limits are ever checked.
	flood_register_event('dh_login_code_try', 86400, $uid);
	if (!flood_is_allowed('dh_login_code_try', DH_LC_TRIES_PER_HOUR + 1, 3600, $uid)
		|| !flood_is_allowed('dh_login_code_try', DH_LC_TRIES_PER_DAY + 1, 86400, $uid))
		return 'too_many';
	$try = _dh_login_code_hash($uid, preg_replace('/\D/', '', (string) $input));
	foreach ($hashes as $id => $h)
		if (hash_equals($h, $try))
		{
			// A code works once: of requests sent at the same moment, only the one that removes its row gets in.
			if ($id !== 'session' && db_delete('dh_login_code_sent')->condition('lcs_id', $id)->condition('lcs_uid', $uid)->execute() != 1)
				return 'wrong';
			dh_login_code_forget($uid);   // the other emails' codes stop working too
			flood_clear_event('dh_login_code_try', $uid);
			return 'ok';
		}
	return 'wrong';
}

function dh_login_code_check($input)
{
	$p = dh_login_code_pending();
	if (!$p)
		return 'none';
	if ($p['status'] == 'locked')
		return 'locked';
	$hashes = dh_login_code_valid_codes($p['uid']);
	if (empty($p['stored']) && $p['hash'] !== '' && REQUEST_TIME <= $p['expires'])
		$hashes['session'] = $p['hash'];   // a code sent before codes were stored (kept in its session only)
	if (!$hashes)
		return $p['hash'] !== '' ? 'expired' : 'none';
	$r = dh_login_code_verify($p['uid'], $input, $hashes);
	if ($r == 'too_many')
		return _dh_login_code_lock($p['uid']);
	if ($r == 'ok')
		return 'ok';
	$_SESSION['dh_login_code']['tries'] = ++$p['tries'];
	if ($p['tries'] >= DH_LC_MAX_TRIES)
		return _dh_login_code_lock($p['uid']);
	return 'wrong';
}

function _dh_login_code_lock($uid)
{
	$_SESSION['dh_login_code']['status'] = 'locked';
	watchdog('login code', 'Too many wrong login codes for user @uid.', array('@uid' => $uid), WATCHDOG_WARNING);
	return 'locked';
}

/* Keyed hashes of the newest codes emailed to this account that still work (at most DH_LC_VALID_CODES). */
function dh_login_code_valid_codes($uid)   // lcs_id => hash of the newest codes that still work
{
	return db_query_range('SELECT lcs_id, lcs_hash FROM dh_login_code_sent WHERE lcs_uid = :u AND lcs_expires >= :now ORDER BY lcs_id DESC',
		0, DH_LC_VALID_CODES, array(':u' => (int) $uid, ':now' => REQUEST_TIME))->fetchAllKeyed();
}
function dh_login_code_valid_hashes($uid)
{
	return array_values(dh_login_code_valid_codes($uid));
}

/* Make every emailed code of this account stop working. */
function dh_login_code_forget($uid)
{
	if (db_table_exists('dh_login_code_sent'))
		db_delete('dh_login_code_sent')->condition('lcs_uid', (int) $uid)->execute();
}

/* What to do with this request: 'allow'; for a session waiting for its code 'deliver' (show the code page now),
   'page' (send to the code page) or 'json' (refuse an app/API call); for a session logged in through an app
   'app-only' (refuse a website page). Switching the feature off releases all of them. */
function dh_login_code_gate_action($path)
{
	global $user;
	if (!dh_login_code_enabled())
	{
		unset($_SESSION['dh_login_code'], $_SESSION['dh_login_code_app']);
		return 'allow';
	}
	$path = (string) $path;
	if ($path === 'user/logout')
		return 'allow';
	$channel = dh_login_code_channel($path);
	if (!empty($_SESSION['dh_login_code_app']) && !empty($user->uid) && (int) $_SESSION['dh_login_code_app'] === (int) $user->uid)
		return $channel == 'app' ? 'allow' : 'app-only';
	$p = dh_login_code_pending();
	if (!$p)
		return 'allow';
	if ($path === 'login-code')
		return 'deliver';
	if ($channel == 'app')
		return 'json';
	// Remember the first real page asked for (with its query, e.g. the new-password page's one-time token), not the
	// login pages, a reset link opened again, or the account page DIPI shows after every login.
	if ($p['return'] === '' && $path !== '' && !preg_match('#^user(/(login|password|register|\d+|reset/.*))?$#', $path))
	{
		$_SESSION['dh_login_code']['return'] = $path;
		$_SESSION['dh_login_code']['return_query'] = drupal_get_query_parameters(NULL, array('q', 'destination'));
	}
	return 'page';
}

/* hook_init (runs before the other start-of-page checks, see dh_manageapp_module_implements_alter). */
function dh_login_code_gate($path)
{
	$action = dh_login_code_gate_action($path);
	if ($action == 'deliver')
	{
		// Show the code page from here and stop, so later start-of-page checks (forced password change, AT
		// acceptance letters) cannot send a waiting login to their own page and back again in a loop.
		menu_execute_active_handler();
		exit;
	}
	if ($action == 'page')
	{
		unset($_GET['destination']);
		drupal_goto('login-code');
	}
	if ($action == 'json')
	{
		drupal_add_http_header('Status', '403 Forbidden');
		drupal_json_output(array('status' => 'FAIL', 'message' => 'This login is waiting for the emailed login code. Please finish it on the DIPI website.'));
		drupal_exit();
	}
	if ($action == 'app-only')
	{
		drupal_add_http_header('Status', '403 Forbidden');
		drupal_add_http_header('Content-Type', 'text/html; charset=utf-8');
		print '<p>This login was made from an app, so it works only in the app.</p><p>To use the DIPI website, please '
			. l('log out', 'user/logout') . ' and log in on the website.</p>';
		drupal_exit();
	}
}

/* ---- Remembered devices ---- */

function dh_login_code_device_token()
{
	$t = isset($_COOKIE[DH_LC_COOKIE]) ? (string) $_COOKIE[DH_LC_COOKIE] : '';
	return preg_match('/^[A-Za-z0-9_-]{32,128}$/', $t) ? $t : '';
}

/* The remembered device of this person with this token, of this kind ('web' = a browser, 'app' = an AT app phone: a token of
   one kind never works as the other), or 0. Changes nothing. */
function _dh_login_code_device_id($uid, $token, $kind)
{
	if ($token === '')
		return 0;
	// ld_expires 0 = no end date (the default): kept until the person removes it.
	return (int) db_query("select ld_id from dh_login_device where ld_uid = :u and ld_kind = :k and ld_token_hash = :h and (ld_expires = 0 or ld_expires > :now) limit 1",
		array(':u' => (int) $uid, ':k' => $kind, ':h' => hash('sha256', $token), ':now' => REQUEST_TIME))->fetchField();
}
/* Is this device token remembered for this person? Marks it used. $ip = network address to show ('' for the AT app, whose
   calls come from the app's server). */
function _dh_login_code_known_device($uid, $token, $ip, $kind)
{
	$id = _dh_login_code_device_id($uid, $token, $kind);
	if (!$id)
		return FALSE;
	db_update('dh_login_device')->fields(array('ld_last_used' => REQUEST_TIME, 'ld_ip' => substr($ip, 0, 45)))->condition('ld_id', $id)->execute();
	return TRUE;
}
function dh_login_code_trusted($uid, $token)
{
	if (!_dh_login_code_known_device($uid, $token, ip_address(), 'web'))
		return FALSE;
	// Browsers keep a cookie for 400 days at most: renew it at every login, so a device in use stays known.
	_dh_login_code_set_cookie($token);
	return TRUE;
}

/* Remember this browser for this person. One cookie per browser; a colleague on the same browser gets their own row. */
function dh_login_code_trust($uid)
{
	$token = dh_login_code_device_token();
	if ($token === '')
		$token = drupal_random_key(32);
	_dh_login_code_remember($uid, $token, isset($_SERVER['HTTP_USER_AGENT']) ? $_SERVER['HTTP_USER_AGENT'] : '', ip_address(), 'web');
	_dh_login_code_set_cookie($token);
}
function _dh_login_code_remember($uid, $token, $agent, $ip, $kind)
{
	$uid = (int) $uid;
	$hash = hash('sha256', $token);
	$expired = db_and()->condition('ld_expires', 0, '>')->condition('ld_expires', REQUEST_TIME, '<');
	db_delete('dh_login_device')
		->condition(db_or()->condition($expired)->condition(db_and()->condition('ld_token_hash', $hash)->condition('ld_kind', $kind)))
		->condition('ld_uid', $uid)
		->execute();
	$days = (int) variable_get('dh_login_code_trust_days', 0);
	db_insert('dh_login_device')->fields(array(
		'ld_uid' => $uid,
		'ld_kind' => $kind,
		'ld_token_hash' => $hash,
		'ld_created' => REQUEST_TIME,
		'ld_last_used' => REQUEST_TIME,
		'ld_expires' => $days > 0 ? REQUEST_TIME + $days * 86400 : 0,
		'ld_ip' => substr($ip, 0, 45),
		'ld_agent' => substr($agent, 0, 255),
	))->execute();
}

function _dh_login_code_set_cookie($token)
{
	global $is_https;
	$_COOKIE[DH_LC_COOKIE] = $token;
	if (drupal_is_cli() || headers_sent())
		return;
	$params = session_get_cookie_params();
	setcookie(DH_LC_COOKIE, $token, array('expires' => REQUEST_TIME + 365 * 86400, 'path' => '/',
		'domain' => $params['domain'], 'secure' => !empty($is_https), 'httponly' => TRUE, 'samesite' => 'Lax'));
}

/* ---- Known devices tab (user/%user/devices): see and remove remembered computers and phones ---- */

/* Own account, or an administrator; only while the login code is switched on. */
function dh_login_code_devices_access($account)
{
	global $user;
	if (!dh_login_code_enabled() || empty($user->uid) || empty($account->uid))
		return FALSE;
	return (int) $user->uid === (int) $account->uid || user_access('administer users');
}

function dh_login_code_devices($uid)
{
	return db_query("select * from dh_login_device where ld_uid = :u and (ld_expires = 0 or ld_expires > :now) order by ld_last_used desc, ld_id desc",
		array(':u' => (int) $uid, ':now' => REQUEST_TIME))->fetchAll();
}

/* "Chrome on Windows" from the browser's description. Order matters: Edge, Opera and Samsung also say Chrome and Safari. */
function dh_login_code_device_name($agent, $kind = 'web')
{
	$agent = (string) $agent;
	if ($kind === 'app')
		return $agent;   // an AT app phone: its cleaned name (dh_login_code_atapp). A browser's text is never shown as it is.
	$browser = 'Unknown browser';
	foreach (array('Edg/' => 'Edge', 'EdgA/' => 'Edge', 'EdgiOS/' => 'Edge', 'OPR/' => 'Opera', 'SamsungBrowser/' => 'Samsung Internet',
		'UCBrowser/' => 'UC Browser', 'Firefox/' => 'Firefox', 'FxiOS/' => 'Firefox', 'CriOS/' => 'Chrome', 'Chrome/' => 'Chrome',
		'Safari/' => 'Safari') as $mark => $name)
		if (strpos($agent, $mark) !== FALSE)
		{
			$browser = $name;
			break;
		}
	foreach (array('iPhone' => 'iPhone', 'iPad' => 'iPad', 'Android' => 'Android', 'Windows' => 'Windows', 'CrOS' => 'Chromebook',
		'Macintosh' => 'Mac', 'Linux' => 'Linux') as $mark => $name)
		if (strpos($agent, $mark) !== FALSE)
			return $browser . ' on ' . $name;
	return $browser;
}

/* 198.51.x.x / 2001:db8:x - enough to recognise a network, not the exact address. */
function dh_login_code_mask_ip($ip)
{
	$ip = (string) $ip;
	if (preg_match('/^(\d{1,3})\.(\d{1,3})\.\d{1,3}\.\d{1,3}$/', $ip, $m))
		return $m[1] . '.' . $m[2] . '.x.x';
	if (strpos($ip, ':') !== FALSE)
	{
		$parts = explode(':', $ip);
		return $parts[0] . ':' . (isset($parts[1]) ? $parts[1] : '') . ':x';
	}
	return '';
}

/* Remove one device of this account (a number belonging to someone else removes nothing). Returns rows removed. */
function dh_login_code_device_remove($uid, $ld_id)
{
	return db_delete('dh_login_device')->condition('ld_uid', (int) $uid)->condition('ld_id', (int) $ld_id)->execute();
}

/* Remove all devices of this account except the one with $keep_hash ('' = remove all). Returns rows removed. */
function dh_login_code_device_remove_others($uid, $keep_hash)
{
	$q = db_delete('dh_login_device')->condition('ld_uid', (int) $uid);
	if ($keep_hash !== '')
		$q->condition('ld_token_hash', $keep_hash, '<>');
	return $q->execute();
}

/* End every login of this account except the session $keep_sid ('' = all). A removed phone may still be logged in. */
function dh_login_code_end_other_sessions($uid, $keep_sid)
{
	$uid = (int) $uid;
	if ($uid <= 0)
		return 0;
	$q = db_delete('sessions')->condition('uid', $uid);
	if ($keep_sid !== '')
		$q->condition('sid', $keep_sid, '<>')->condition('ssid', $keep_sid, '<>');
	return $q->execute();
}

/* The device this browser is, for this account ('' if none). */
function _dh_login_code_this_device_hash($account)
{
	global $user;
	$token = dh_login_code_device_token();
	return ($token !== '' && (int) $user->uid === (int) $account->uid) ? hash('sha256', $token) : '';
}

/* hook_user_update: a new password removes every other device. Drupal itself already ends the other logins. */
function dh_login_code_password_changed($account)
{
	if (empty($account->uid))
		return;
	dh_login_code_forget($account->uid);   // codes emailed for the old password stop working
	if (!db_table_exists('dh_login_device'))
		return;
	$n = dh_login_code_device_remove_others($account->uid, _dh_login_code_this_device_hash($account));
	if ($n)
		watchdog('login code', 'Password changed for user @uid: @n other remembered device(s) removed.', array('@uid' => $account->uid, '@n' => $n));
}

function dh_login_code_devices_page($account)
{
	global $user;
	$own = (int) $user->uid === (int) $account->uid;
	drupal_set_title('Known devices');
	$this_hash = _dh_login_code_this_device_hash($account);
	$rows = array();
	foreach (dh_login_code_devices($account->uid) as $d)
	{
		$name = check_plain(dh_login_code_device_name($d->ld_agent, $d->ld_kind));
		if ($this_hash !== '' && $d->ld_token_hash === $this_hash)
			$name .= ' <b>(this device)</b>';
		$rows[] = array(
			$name,
			check_plain(format_date($d->ld_created, 'custom', 'j M Y')),
			check_plain(format_date($d->ld_last_used, 'custom', 'j M Y, H:i')),
			check_plain(dh_login_code_mask_ip($d->ld_ip)),
			l('Remove', 'user/' . (int) $account->uid . '/devices/remove/' . (int) $d->ld_id),
		);
	}
	$who = $own ? 'your account' : 'the account "' . check_plain($account->name) . '"';
	$out = '<p>These computers and phones can log in to ' . $who . ' without an emailed code. '
		. 'Remove any you do not recognise or no longer use: it will need a new code at its next login.</p>';
	if (!$rows)
		return $out . '<p>No computers or phones are remembered for ' . $who . '.</p>';
	$out .= theme('table', array('header' => array('Device', 'First confirmed', 'Last used', 'Last address', ''), 'rows' => $rows));
	$out .= '<p>' . l($own ? 'Remove all other computers and phones' : 'Remove all computers and phones',
		'user/' . (int) $account->uid . '/devices/remove-others') . '</p>';
	return $out;
}

/* After a removal: end the account's other logins (an administrator's removal ends all of them). */
function _dh_login_code_after_remove($account)
{
	global $user;
	$own = (int) $user->uid === (int) $account->uid;
	$ended = dh_login_code_end_other_sessions($account->uid, $own ? session_id() : '');
	return $own ? 'You were logged out on other computers and phones (' . (int) $ended . ').'
		: 'The account was logged out everywhere (' . (int) $ended . ').';
}

function dh_login_code_device_remove_form($form, &$form_state, $account, $ld_id)
{
	$d = ctype_digit((string) $ld_id) ? db_query("select * from dh_login_device where ld_id = :id and ld_uid = :u",
		array(':id' => (int) $ld_id, ':u' => (int) $account->uid))->fetchObject() : FALSE;
	if (!$d)
	{
		drupal_not_found();
		drupal_exit();
	}
	global $user;
	$own = (int) $user->uid === (int) $account->uid;
	$form_state['dh_device'] = array('account' => $account, 'ld_id' => (int) $d->ld_id);
	$desc = 'It will need an emailed code at its next login. ' . ($own
		? 'Your account will also be logged out on all other computers and phones (not this one); remembered ones can log in again without a code.'
		: 'This account will also be logged out everywhere.');
	// confirm_form() shows the question as given (no escaping).
	return confirm_form($form, 'Remove "' . check_plain(dh_login_code_device_name($d->ld_agent, $d->ld_kind)) . '" (last used ' . check_plain(format_date($d->ld_last_used, 'custom', 'j M Y')) . ')?',
		'user/' . (int) $account->uid . '/devices', $desc, 'Remove', 'Cancel');
}

function dh_login_code_device_remove_form_submit($form, &$form_state)
{
	global $user;
	$account = $form_state['dh_device']['account'];
	$n = dh_login_code_device_remove($account->uid, $form_state['dh_device']['ld_id']);
	watchdog('login code', 'User @actor removed remembered device @id of user @uid.',
		array('@actor' => $user->uid, '@id' => $form_state['dh_device']['ld_id'], '@uid' => $account->uid));
	drupal_set_message(($n ? 'The device was removed. ' : '') . _dh_login_code_after_remove($account));
	$form_state['redirect'] = 'user/' . (int) $account->uid . '/devices';
}

function dh_login_code_device_remove_others_form($form, &$form_state, $account)
{
	global $user;
	$own = (int) $user->uid === (int) $account->uid;
	$form_state['dh_device'] = array('account' => $account);
	$q = $own ? 'Remove all other computers and phones?' : 'Remove all computers and phones of "' . check_plain($account->name) . '"?';   // shown unescaped
	$desc = $own ? 'They will need an emailed code at their next login, and your account will be logged out on them. This computer or phone stays.'
		: 'They will need an emailed code at their next login, and this account will be logged out everywhere.';
	return confirm_form($form, $q, 'user/' . (int) $account->uid . '/devices', $desc, 'Remove', 'Cancel');
}

function dh_login_code_device_remove_others_form_submit($form, &$form_state)
{
	global $user;
	$account = $form_state['dh_device']['account'];
	$n = dh_login_code_device_remove_others($account->uid, _dh_login_code_this_device_hash($account));
	watchdog('login code', 'User @actor removed @n remembered device(s) of user @uid.', array('@actor' => $user->uid, '@n' => $n, '@uid' => $account->uid));
	drupal_set_message((int) $n . ' device(s) removed. ' . _dh_login_code_after_remove($account));
	$form_state['redirect'] = 'user/' . (int) $account->uid . '/devices';
}

/* ---- Email ---- */

/* hook_mail 'login_code' (called from dh_manageapp_mail). Simple English; the code is not in the subject. */
function dh_login_code_mail(&$message, $params)
{
	$account = $params['account'];
	$message['subject'] = 'DIPI login code';
	$message['body'][] = 'Your DIPI login code is: ' . $params['code'];
	$message['body'][] = 'It works for ' . (int) $params['minutes'] . ' minutes.';
	$device = isset($params['device']) && $params['device'] !== '' ? $params['device'] : 'a computer or phone';
	if ($device === 'Unknown browser')
		$device = 'an unknown browser';
	$when = format_date(REQUEST_TIME, 'custom', 'j M Y, H:i');
	if (!empty($params['app']))
	{
		// No network address (the app's calls come from the app's server) and no phone name (whoever has the password chooses
		// that text, so it could carry a false phone number or link into DIPI's own email).
		$message['body'][] = 'Someone tried to log in as "' . $account->name . '" with your DIPI password, from the AT Vipassana app on ' . $when . '.';
		$message['body'][] = 'Is this you? Then type the code in the AT Vipassana app.';
	}
	else
	{
		$message['body'][] = 'Someone tried to log in to DIPI as "' . $account->name . '" with your password, from ' . $device
			. ' (network address ' . $params['ip'] . ') on ' . $when . '.';
		$message['body'][] = 'Is this you? Then type the code on the DIPI page.';
	}
	$message['body'][] = 'If this was not you, someone else has your DIPI password. Do not give this code to anyone, and change your'
		. ' password now to a strong one that you do not use anywhere else (in DIPI: User account → Edit).';
	$message['body'][] = 'DIPI never asks for this code by phone, WhatsApp or email.';
}

/* a*****@g****.com */
function dh_login_code_mask_mail($mail)
{
	if (!preg_match('/^([^@]+)@([^.]+)(\..+)$/', (string) $mail, $m))
		return '';
	return substr($m[1], 0, 1) . str_repeat('*', max(1, strlen($m[1]) - 1)) . '@'
		. substr($m[2], 0, 1) . str_repeat('*', max(1, strlen($m[2]) - 1)) . $m[3];
}

/* ---- The code page: login-code ---- */

function dh_login_code_page()
{
	if (!dh_login_code_pending())
		drupal_goto('<front>');
	drupal_set_title('Check your email');
	return drupal_get_form('dh_login_code_form');
}

function dh_login_code_form($form, &$form_state)
{
	$p = dh_login_code_pending();
	$account = user_load($p['uid']);
	$logout = l('Log out', 'user/logout');
	$minutes = (int) variable_get('dh_login_code_minutes', 15);

	// Codes from earlier emails still work when the hourly limit stops a new one.
	$earlier = $p['status'] == 'throttled' && dh_login_code_valid_hashes($p['uid']);
	if ($p['status'] == 'nomail')
		$text = 'This account has no email address, so DIPI cannot send the login code. Please ask your registrar to add your email address to your DIPI account, then log in again.';
	elseif ($p['status'] == 'throttled' && !$earlier)
		$text = 'Too many login codes were sent for this account in the last hour. Please try again after an hour.';
	elseif ($p['status'] == 'locked')
		$text = 'Too many wrong codes. Please log in again.';
	if (isset($text))
	{
		$form['msg'] = array('#markup' => '<p>' . $text . '</p><p>' . $logout . '</p>');
		return $form;
	}

	$slow = 'The email can take 1–2 minutes. Please wait for it, and check your Spam folder too. If you got more than one email, the code from any of the last ' . DH_LC_VALID_CODES . ' emails works.';
	if ($p['status'] == 'mailfail')
		$intro = 'DIPI could not send the email just now. Please press "Send a new code".';
	elseif ($earlier)
		$intro = 'Many login codes were sent for this account in the last hour, so DIPI did not send a new one. Please type the code from one of the emails DIPI sent to <b>'
			. check_plain(dh_login_code_mask_mail($account->mail)) . '</b> in the last ' . $minutes . ' minutes.';
	else
		$intro = 'DIPI does not know this computer or phone yet. We sent a 6-digit code to <b>'
			. check_plain(dh_login_code_mask_mail($account->mail)) . '</b>. It works for ' . $minutes . ' minutes.';
	$form['msg'] = array('#markup' => '<p>' . $intro . '</p><p>' . $slow . '</p>');
	$form['code'] = array(
		'#type' => 'textfield',
		'#title' => 'Login code',
		'#size' => 10,
		'#maxlength' => 12,
		'#required' => TRUE,
		'#attributes' => array('inputmode' => 'numeric', 'autocomplete' => 'one-time-code', 'autofocus' => 'autofocus'),
	);
	$form['remember'] = array(
		'#type' => 'checkbox',
		'#title' => 'Remember this computer or phone (untick this on a shared or public computer)',
		'#default_value' => 1,
	);
	$form['actions'] = array('#type' => 'actions');
	$form['actions']['submit'] = array('#type' => 'submit', '#value' => 'Continue');
	if (!$earlier)
		$form['actions']['resend'] = array(
			'#type' => 'submit',
			'#value' => 'Send a new code',
			'#limit_validation_errors' => array(),
			'#validate' => array(),
			'#submit' => array('dh_login_code_form_resend'),
		);
	$form['logout'] = array('#markup' => '<p>Not you? ' . $logout . '</p>', '#weight' => 101);   // below the buttons (100)
	return $form;
}

function dh_login_code_form_validate($form, &$form_state)
{
	$result = dh_login_code_check($form_state['values']['code']);
	$form_state['dh_login_code_result'] = $result;
	if ($result == 'wrong')
		form_set_error('code', 'That code is not right. Please check the email and try again.');
	elseif ($result == 'expired')
		form_set_error('code', 'This code is too old. Please press "Send a new code".');
	elseif ($result == 'locked')
		_dh_login_code_logout('Too many wrong codes. Please log in again.');
	elseif ($result != 'ok')
		form_set_error('code', 'Please press "Send a new code".');
}

function dh_login_code_form_submit($form, &$form_state)
{
	if (isset($form_state['dh_login_code_result']) && $form_state['dh_login_code_result'] == 'ok')
		dh_login_code_finish(!empty($form_state['values']['remember']));
}

function dh_login_code_form_resend($form, &$form_state)
{
	$p = dh_login_code_pending();
	if (!$p)
		drupal_goto('<front>');
	if ($p['sent'] && REQUEST_TIME - $p['sent'] < 60)
	{
		drupal_set_message('Please wait a minute before asking for a new code.', 'warning');
		return;
	}
	if (dh_login_code_start(user_load($p['uid'])) == 'sent')
		drupal_set_message('A new code was sent.');
}

/* The right code: DIPI opens, at the page the person was going to. */
function dh_login_code_finish($remember)
{
	$p = dh_login_code_pending();
	unset($_SESSION['dh_login_code']);
	if ($remember)
		dh_login_code_trust($p['uid']);
	watchdog('login code', 'Login confirmed with the emailed code for user @uid (device remembered: @r).',
		array('@uid' => $p['uid'], '@r' => $remember ? 'yes' : 'no'));
	if ($p['return'] !== '')
		drupal_goto($p['return'], array('query' => $p['return_query']));
	drupal_goto('<front>');
}

function _dh_login_code_logout($message)
{
	global $user;
	unset($_SESSION['dh_login_code']);
	module_invoke_all('user_logout', $user);
	session_destroy();
	$user = drupal_anonymous_user();
	drupal_set_message($message, 'error');
	drupal_goto('user/login');
}

/* ---------- AT Vipassana app (dipi_api check-cred / update-cred) ---------- */

/* Called by check-cred only after the right password, when dh_login_code_atapp is on. A phone DIPI does not know needs a code
   emailed to the DIPI login's email; the right code remembers the phone and hands the app a long random device token (DIPI keeps
   only its sha256). $code = code typed ('' = none: send one), $token = the phone's device token ('' = none), $device = phone
   name from the app. Returns Status + Message (+ MaskedEmail, + DeviceToken once the right code is typed). Status OK = log in. */
function dh_login_code_atapp($account, $code, $token, $device)
{
	$uid = (int) $account->uid;
	if (dh_login_code_atapp_phone_known($uid, $token))
		return array('Status' => 'OK', 'Message' => 'Crednetials match');   // (spelling kept: old apps may compare it)
	$device = dh_login_code_app_device_name($device);
	$masked = dh_login_code_mask_email($account->mail);
	$box = 'Please type it here. The email can take 1-2 minutes; please check the Spam folder too. If you got more than one email, the code from any of the last 3 emails works.';

	if (trim((string) $code) !== '')
	{
		$codes = dh_login_code_valid_codes($uid);
		if (!$codes)
			return array('Status' => 'CODE_EXPIRED', 'Message' => 'This code is too old or was already used. Please ask for a new code.');
		$r = dh_login_code_verify($uid, $code, $codes);
		if ($r == 'too_many')
		{
			watchdog('login code', 'Too many wrong login codes for user @uid (AT app).', array('@uid' => $uid), WATCHDOG_WARNING);
			return array('Status' => 'TOO_MANY', 'Message' => 'Too many wrong codes. Please try again after an hour.');
		}
		if ($r != 'ok')
			return array('Status' => 'WRONG_CODE', 'Message' => 'This code is not right. Please check the latest email from DIPI and try again.', 'MaskedEmail' => $masked);
		$new = drupal_random_key(32);   // always a new token: a token sent with the code is never taken over
		_dh_login_code_remember($uid, $new, DH_LC_APP_AGENT . ($device !== '' ? $device : 'unknown phone'), '', 'app');
		watchdog('login code', 'AT app login confirmed for user @uid.', array('@uid' => $uid));
		return array('Status' => 'OK', 'Message' => 'Crednetials match', 'DeviceToken' => $new);
	}

	// At most one email a minute: the app may ask again before the first email comes.
	$s = _dh_login_code_send($account, array('app' => TRUE), 60);
	if ($s['status'] != 'recent')
		watchdog('login code', 'AT app login code @status for user @uid.', array('@status' => $s['status'], '@uid' => $uid),
			$s['status'] == 'sent' ? WATCHDOG_INFO : WATCHDOG_WARNING);
	if ($s['status'] == 'sent' || $s['status'] == 'recent')
		return array('Status' => 'CODE_NEEDED', 'Message' => 'DIPI sent a login code to ' . $masked . '. ' . $box, 'MaskedEmail' => $masked);
	if ($s['status'] == 'nomail')
		return array('Status' => 'NO_EMAIL', 'Message' => 'Your DIPI login has no email address, so DIPI cannot send a login code. Please ask the DIPI team to add your email address.');
	if ($s['status'] == 'throttled')
		return dh_login_code_valid_hashes($uid)
			? array('Status' => 'CODE_NEEDED', 'MaskedEmail' => $masked, 'Message' => 'Many login codes were sent for this login in the last hour, so DIPI did not send a new one. Please type the code from one of the emails sent to ' . $masked . ' in the last 15 minutes.')
			: array('Status' => 'TOO_MANY', 'Message' => 'Too many login codes were sent for this login in the last hour. Please try again after an hour.');
	return array('Status' => 'FAIL', 'Message' => 'DIPI could not send the login code email. Please try again in a few minutes.');
}

/* Is this the device token of a phone remembered for this person by the AT app? _known marks it used; _seen changes nothing. */
function dh_login_code_atapp_phone_known($uid, $token)
{
	$token = (string) $token;
	return preg_match('/^[A-Za-z0-9_-]{32,128}$/', $token) && _dh_login_code_known_device($uid, $token, '', 'app');
}
function dh_login_code_atapp_phone_seen($uid, $token)
{
	$token = (string) $token;
	return preg_match('/^[A-Za-z0-9_-]{32,128}$/', $token) && _dh_login_code_device_id($uid, $token, 'app') > 0;
}

/* Password changed in the AT app: codes emailed for the old password stop working, every other computer and phone needs a
   new code, and the person's open DIPI logins end. $token = this phone's device token ('' = none: remove all). */
function dh_login_code_atapp_password_changed($uid, $token)
{
	dh_login_code_forget($uid);
	$keep = preg_match('/^[A-Za-z0-9_-]{32,128}$/', (string) $token) ? hash('sha256', $token) : '';
	$n = dh_login_code_device_remove_others($uid, $keep);
	// The app's password change is a direct update, so Drupal's own "end other logins" does not run: end them here (the
	// app server's own DIPI login is another account and stays).
	$ended = dh_login_code_end_other_sessions($uid, '');
	if ($n || $ended)
		watchdog('login code', 'Password changed in the AT app for user @uid: @n other remembered device(s) removed, @s DIPI login(s) ended.',
			array('@uid' => $uid, '@n' => $n, '@s' => $ended));
}

/* The phone name the app sends, made safe to show and email: letters, digits and simple signs only, at most 60 characters. */
function dh_login_code_app_device_name($name)
{
	$name = (string) preg_replace('/[^\p{L}\p{N} .,()\/_+\-]+/u', ' ', (string) $name);
	return trim(drupal_substr(trim(preg_replace('/\s+/', ' ', $name)), 0, 60));
}

/* zzq71@example.com -> z****@e******.com : enough for the person to know which email to look in. */
function dh_login_code_mask_email($mail)
{
	$mail = (string) $mail;
	$at = strrpos($mail, '@');
	if (!$at)
		return '';
	$domain = substr($mail, $at + 1);
	$dot = strpos($domain, '.');
	$mask = function ($s) { return $s === '' ? '' : drupal_substr($s, 0, 1) . str_repeat('*', max(1, drupal_strlen($s) - 1)); };
	return $mask(substr($mail, 0, $at)) . '@' . $mask($dot === FALSE ? $domain : substr($domain, 0, $dot)) . ($dot === FALSE ? '' : substr($domain, $dot));
}
