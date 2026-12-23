<?php
/**
 * Login code for new devices (23 Dec 2026).
 *
 * A person who logs in on the website from a computer or phone DIPI does not know yet gets a 6-digit code by email, and DIPI opens only after the code is typed. A confirmed device is
 * remembered for 30 days (cookie DIPIDEV; only its sha256 is stored, in dh_login_device). The login itself still
 * happens as before; until the code is typed, dh_login_code_gate() (run first in hook_init) lets that session see
 * only the code page and "Log out", and refuses app/API calls.
 *
 * Not asked: server accounts (roles in dh_login_code_exempt_roles) logging in from their own server's address
 * (dh_login_code_exempt_ips), and - in this first step - the Dipi App / API logins. An app login gets a session
 * that works only for app calls, so a stolen password cannot reach the website through an app door.
 * Password-reset links also get the code, so a reset link alone never opens DIPI; after the code DIPI goes on to the
 * new-password page.
 *
 * Settings (Drupal variables): dh_login_code_enabled (default 0 = off), dh_login_code_exempt_roles,
 * dh_login_code_exempt_ips, dh_login_code_minutes (15), dh_login_code_trust_days (30).
 * Table: deploy/2026-12-23-login-code-schema.sql. Test: tests/test-login-code.php.
 */

define('DH_LC_COOKIE', 'DIPIDEV');
define('DH_LC_MAX_TRIES', 5);          // wrong codes for one emailed code, then the login ends
define('DH_LC_SENDS_PER_HOUR', 5);     // codes emailed per account per hour
define('DH_LC_WRONG_PER_HOUR', 10);    // wrong codes per account per hour, across logins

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
function dh_login_code_start($account)
{
	$uid = (int) $account->uid;
	$minutes = (int) variable_get('dh_login_code_minutes', 15);
	$old = isset($_SESSION['dh_login_code']) ? $_SESSION['dh_login_code'] : NULL;
	$same = $old && (int) $old['uid'] === $uid;
	$p = array('uid' => $uid, 'status' => 'sent', 'hash' => '', 'expires' => 0, 'tries' => 0, 'sent' => 0,
		'return' => $same ? $old['return'] : '', 'return_query' => $same ? $old['return_query'] : array());

	if (empty($account->mail) || !valid_email_address($account->mail))
		$p['status'] = 'nomail';
	elseif (!flood_is_allowed('dh_login_code_send', DH_LC_SENDS_PER_HOUR, 3600, $uid))
		$p['status'] = 'throttled';
	else
	{
		$code = sprintf('%06d', random_int(0, 999999));
		flood_register_event('dh_login_code_send', 3600, $uid);
		$message = drupal_mail('dh_manageapp', 'login_code', $account->mail, user_preferred_language($account),
			array('account' => $account, 'code' => $code, 'minutes' => $minutes, 'ip' => ip_address()));
		$p['hash'] = _dh_login_code_hash($uid, $code);
		$p['expires'] = REQUEST_TIME + $minutes * 60;
		$p['sent'] = REQUEST_TIME;
		if (empty($message['result']))
			$p['status'] = 'mailfail';
	}
	$_SESSION['dh_login_code'] = $p;
	watchdog('login code', 'Login code @status for user @uid.', array('@status' => $p['status'], '@uid' => $uid),
		$p['status'] == 'sent' ? WATCHDOG_INFO : WATCHDOG_WARNING);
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
function dh_login_code_check($input)
{
	$p = dh_login_code_pending();
	if (!$p)
		return 'none';
	if ($p['status'] == 'locked')
		return 'locked';
	if ($p['hash'] === '')
		return 'none';
	if (REQUEST_TIME > $p['expires'])
		return 'expired';
	$code = preg_replace('/\D/', '', (string) $input);
	if (hash_equals($p['hash'], _dh_login_code_hash($p['uid'], $code)))
		return 'ok';

	$_SESSION['dh_login_code']['tries'] = ++$p['tries'];
	flood_register_event('dh_login_code_wrong', 3600, $p['uid']);
	if ($p['tries'] >= DH_LC_MAX_TRIES || !flood_is_allowed('dh_login_code_wrong', DH_LC_WRONG_PER_HOUR, 3600, $p['uid']))
	{
		$_SESSION['dh_login_code']['status'] = 'locked';
		watchdog('login code', 'Too many wrong login codes for user @uid.', array('@uid' => $p['uid']), WATCHDOG_WARNING);
		return 'locked';
	}
	return 'wrong';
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

function dh_login_code_trusted($uid, $token)
{
	if ($token === '')
		return FALSE;
	$id = db_query("select ld_id from dh_login_device where ld_uid = :u and ld_token_hash = :h and ld_expires > :now limit 1",
		array(':u' => (int) $uid, ':h' => hash('sha256', $token), ':now' => REQUEST_TIME))->fetchField();
	if (!$id)
		return FALSE;
	db_update('dh_login_device')->fields(array('ld_last_used' => REQUEST_TIME))->condition('ld_id', $id)->execute();
	return TRUE;
}

/* Remember this browser for this person. One cookie per browser; a colleague on the same browser gets their own row. */
function dh_login_code_trust($uid)
{
	$uid = (int) $uid;
	$token = dh_login_code_device_token();
	if ($token === '')
		$token = drupal_random_key(32);
	$hash = hash('sha256', $token);
	db_delete('dh_login_device')
		->condition(db_or()->condition('ld_expires', REQUEST_TIME, '<')->condition('ld_token_hash', $hash))
		->condition('ld_uid', $uid)
		->execute();
	db_insert('dh_login_device')->fields(array(
		'ld_uid' => $uid,
		'ld_token_hash' => $hash,
		'ld_created' => REQUEST_TIME,
		'ld_last_used' => REQUEST_TIME,
		'ld_expires' => REQUEST_TIME + (int) variable_get('dh_login_code_trust_days', 30) * 86400,
		'ld_ip' => substr(ip_address(), 0, 45),
		'ld_agent' => substr(isset($_SERVER['HTTP_USER_AGENT']) ? $_SERVER['HTTP_USER_AGENT'] : '', 0, 255),
	))->execute();
	_dh_login_code_set_cookie($token);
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

/* ---- Email ---- */

/* hook_mail 'login_code' (called from dh_manageapp_mail). Simple English; the code is not in the subject. */
function dh_login_code_mail(&$message, $params)
{
	$account = $params['account'];
	$message['subject'] = 'DIPI login code';
	$message['body'][] = 'Your DIPI login code is: ' . $params['code'];
	$message['body'][] = 'It works for ' . (int) $params['minutes'] . ' minutes.';
	$message['body'][] = 'Someone signed in to DIPI as "' . $account->name . '" from a computer or phone DIPI does not know yet'
		. ' (network address ' . $params['ip'] . ', ' . format_date(REQUEST_TIME, 'custom', 'j M Y, H:i') . ').'
		. ' If this was you, type the code on the DIPI page.';
	$message['body'][] = 'If this was NOT you: do not give this code to anyone. Someone knows your DIPI password.'
		. ' Please change your password and tell the DIPI team.';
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

	if ($p['status'] == 'nomail')
		$text = 'This account has no email address, so DIPI cannot send the login code. Please ask your registrar to add your email address to your DIPI account, then log in again.';
	elseif ($p['status'] == 'throttled')
		$text = 'Too many login codes were sent for this account in the last hour. Please try again after an hour.';
	elseif ($p['status'] == 'locked')
		$text = 'Too many wrong codes. Please log in again.';
	if (isset($text))
	{
		$form['msg'] = array('#markup' => '<p>' . $text . '</p><p>' . $logout . '</p>');
		return $form;
	}

	if ($p['status'] == 'mailfail')
		$intro = 'DIPI could not send the email just now. Please press "Send a new code".';
	else
		$intro = 'DIPI does not know this computer or phone yet. We sent a 6-digit code to <b>'
			. check_plain(dh_login_code_mask_mail($account->mail)) . '</b>. It works for ' . $minutes . ' minutes.';
	$form['msg'] = array('#markup' => '<p>' . $intro . '</p>');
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
		'#title' => 'Remember this computer or phone for 30 days (untick this on a shared or public computer)',
		'#default_value' => 1,
	);
	$form['actions'] = array('#type' => 'actions');
	$form['actions']['submit'] = array('#type' => 'submit', '#value' => 'Continue');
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
