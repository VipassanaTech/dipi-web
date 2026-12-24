<?php


function create_pdf_from_html($data, $outfile)
{
	// tempnam() creates a 0-byte stub; we append .html and must remove BOTH so the
	// stubs don't pile up in /tmp.
	$stub = tempnam("/tmp", "DIPI-HTML");
	$input = $stub.".html";
	$handle = fopen($input, "w");
	fwrite($handle, $data);
	fclose($handle);

	$cmd = "/usr/local/bin/wkhtmltopdf $input $outfile";
	exec($cmd);
	@unlink($input);
	@unlink($stub);
}

/**
 * Render HTML to an A4 PDF at the given orientation. Smart-shrinking is DISABLED
 * so the page is exactly 96-dpi A4 with 6mm margins (printable 1080x750 CSS px
 * landscape / 750x1080 portrait) — the caller scales content to fill via CSS
 * zoom, which smart-shrinking (shrink-only, never enlarge) cannot do. Missing
 * media (e.g. stripped no-print images) is ignored so a bad resource can't blank
 * the page. Requires the patched-qt wkhtmltopdf (present on local and prod).
 */
function create_pdf_from_html_a4($html, $outfile, $orientation = 'Portrait')
{
	// tempnam() creates a 0-byte stub; we append .html and must remove BOTH so the
	// stubs don't pile up in /tmp.
	$stub = tempnam("/tmp", "DIPI-HTML");
	$input = $stub.".html";
	file_put_contents($input, $html);
	$o = ($orientation === 'Landscape') ? 'Landscape' : 'Portrait';
	// --javascript-delay lets the plan's name-shortening JS run so names are
	// abbreviated exactly as on the page (jQuery is loaded from a CDN).
	$cmd = "/usr/local/bin/wkhtmltopdf --page-size A4 --orientation ".$o
		." -T 6mm -B 6mm -L 6mm -R 6mm --disable-smart-shrinking --javascript-delay 900"
		." --load-error-handling ignore --load-media-error-handling ignore "
		.escapeshellarg($input)." ".escapeshellarg($outfile)." 2>/dev/null";
	exec($cmd);
	@unlink($input);
	@unlink($stub);
}

/**
 * Render HTML on an oversized page (nothing clips), run its JS, and return the
 * marked content's bounding box as array(width_pt, height_pt) via Ghostscript's
 * bbox device. Used to measure a seating section's true rendered size so it can
 * be zoomed to exactly fill an A4 sheet. Returns array(0, 0) on failure.
 */
function dh_html_content_bbox_pt($html)
{
	// tempnam() stubs must be removed too (see create_pdf_from_html_a4).
	$hstub = tempnam("/tmp", "DIPI-MEAS");
	$input = $hstub.".html";
	file_put_contents($input, $html);
	$pstub = tempnam("/tmp", "DIPI-MEAS");
	$pdf = $pstub.".pdf";
	// Very tall page so any real section fits on one page; width covers main+chowky.
	$cmd = "/usr/local/bin/wkhtmltopdf --page-width 500mm --page-height 1500mm"
		." -T 0 -B 0 -L 0 -R 0 --disable-smart-shrinking --javascript-delay 900"
		." --load-error-handling ignore --load-media-error-handling ignore "
		.escapeshellarg($input)." ".escapeshellarg($pdf)." 2>/dev/null";
	exec($cmd);
	$box = array(0, 0);
	$best = -1;
	$out = array();
	exec("gs -q -dBATCH -dNOPAUSE -sDEVICE=bbox ".escapeshellarg($pdf)." 2>&1", $out);
	// Coordinates can be negative; a stray fragment may land on a later page, so
	// keep the largest-area box (the real section content), not just the first.
	foreach ($out as $line) {
		if (preg_match('/HiResBoundingBox:\s*(-?[\d.]+)\s+(-?[\d.]+)\s+(-?[\d.]+)\s+(-?[\d.]+)/', $line, $m)) {
			$w = $m[3] - $m[1];
			$h = $m[4] - $m[2];
			if ($w > 0 && $h > 0 && $w * $h > $best) {
				$best = $w * $h;
				$box = array($w, $h);
			}
		}
	}
	@unlink($input);
	@unlink($hstub);
	@unlink($pdf);
	@unlink($pstub);
	return $box;
}

/**
 * Render HTML to a single PDF page of an arbitrary size (mm), full-bleed (no
 * margins). Used to build the big multi-sheet "canvas" that is then tiled into
 * A4 pages. Runs JS (name shortening) like the A4 renderer.
 */
function create_pdf_from_html_size($html, $outfile, $w_mm, $h_mm)
{
	$stub = tempnam("/tmp", "DIPI-CANV");
	$input = $stub.".html";
	file_put_contents($input, $html);
	$cmd = "/usr/local/bin/wkhtmltopdf --page-width ".$w_mm."mm --page-height ".$h_mm."mm"
		." -T 0 -B 0 -L 0 -R 0 --disable-smart-shrinking --javascript-delay 900"
		." --load-error-handling ignore --load-media-error-handling ignore "
		.escapeshellarg($input)." ".escapeshellarg($outfile)." 2>/dev/null";
	exec($cmd);
	@unlink($input);
	@unlink($stub);
}

/**
 * Tile one big PDF canvas page into cols x rows A4 pages using Ghostscript's
 * PageOffset (crop-to-window), then merge in reading order with pdftk. Adjacent
 * tiles share an $ov_pt overlap strip so nothing is lost to the printer's
 * unprintable margin and centres can overlap-and-tape. Writes $out_pdf.
 *
 * A dotted grey trim/fold line is drawn ~ov/2 inside each sheet's LEADING (on-top)
 * edge only - the left edge when it has a left neighbour, the top edge when it has
 * a top neighbour. The matching edge on the neighbour is covered once the next
 * sheet is laid on top, so it is deliberately left unmarked. Drawn in a second gs
 * pass (no PageOffset) so line coordinates are the plain A4 page.
 */
function dh_tile_pdf_to_a4($big_pdf, $out_pdf, $cols, $rows, $tw_pt, $th_pt, $ov_pt, $canvas_h_pt)
{
	$tiles = array();
	$edge = $ov_pt / 2;   // dotted fold line on the seam: the middle of the shared strip (10mm in)
	for ($r = 0; $r < $rows; $r++) {
		for ($c = 0; $c < $cols; $c++) {
			$ox = -($c * ($tw_pt - $ov_pt));
			$oy = -($canvas_h_pt - $th_pt) + $r * ($th_pt - $ov_pt);
			$rstub = tempnam("/tmp", "DIPI-TILE");
			$raw = $rstub.".pdf";
			$cmd = "gs -q -o ".escapeshellarg($raw)." -sDEVICE=pdfwrite -dFIXEDMEDIA"
				." -dFirstPage=1 -dLastPage=1"
				." -dDEVICEWIDTHPOINTS=".round($tw_pt)." -dDEVICEHEIGHTPOINTS=".round($th_pt)
				." -c \"<</PageOffset [".round($ox, 2)." ".round($oy, 2)."]>> setpagedevice\""
				." -f ".escapeshellarg($big_pdf)." 2>/dev/null";
			exec($cmd);

			// Dotted line on this sheet's own leading edge(s): left if it has a left
			// neighbour, top if it has a top neighbour.
			$draw = '';
			if ($c > 0) $draw .= $edge.' 0 moveto '.$edge.' '.round($th_pt, 2).' lineto ';
			if ($r > 0) $draw .= '0 '.round($th_pt - $edge, 2).' moveto '.round($tw_pt, 2).' '.round($th_pt - $edge, 2).' lineto ';
			if ($draw !== '') {
				$tstub = tempnam("/tmp", "DIPI-TILE");
				$tf = $tstub.".pdf";
				$ep = "<< /EndPage { exch pop 2 ne dup { gsave 0.53 setgray [3 2] 0 setdash 1 setlinewidth ".$draw."stroke grestore } if } bind >>";
				$cmd2 = "gs -q -o ".escapeshellarg($tf)." -sDEVICE=pdfwrite -dFIXEDMEDIA"
					." -dDEVICEWIDTHPOINTS=".round($tw_pt)." -dDEVICEHEIGHTPOINTS=".round($th_pt)
					." -c \"".$ep." setpagedevice\" -f ".escapeshellarg($raw)." 2>/dev/null";
				exec($cmd2);
				@unlink($raw); @unlink($rstub);
				$tiles[] = $tf;
				@unlink($tstub);
			} else {
				$tiles[] = $raw;
				@unlink($rstub);
			}
		}
	}
	$args = implode(' ', array_map('escapeshellarg', $tiles));
	exec("pdftk ".$args." cat output ".escapeshellarg($out_pdf)." 2>/dev/null");
	foreach ($tiles as $t) @unlink($t);
}

function fdf_create($filename, $fields)
{
	$Out = "%FDF-1.2\n%????\n";
	$Out .= "1 0 obj \n<< /FDF << /Fields [\n";

	foreach ($fields as $key => $val )
    {
	     $val = str_replace("\r\n","\n",$val);
	     $val = str_replace("\r"  ,"\n",$val);
	     $Out.= "<< /T (".addcslashes($key,"\n\r\t\\()").") /V (".addcslashes($val,"\n\r\t\\()").") >> \n";
    }


	$Out.= "]\n/F () >>";

	$Out.= ">>\nendobj\ntrailer\n<<\n";
	$Out.= "/Root 1 0 R \n\n>>\n";
	$Out.= "%%EOF";

	file_put_contents($filename, $Out);

}


function xfdf_create($filename, $fields)
{
  // Creates an XFDF File from a 2 dimensional
  // Array Format: "array ("key1" => "content1", "key2" => "content2");
  $xfdf = "<?xml version='1.0' encoding='UTF-8'?>\n";
  $xfdf .= "<xfdf xmlns='http://ns.adobe.com/xfdf/' xml:space='preserve'>\n";
  $xfdf .= "<fields>\n";
  // Loop -> Array to XFDF Data
  foreach ($fields as $key => $val)
  {
    $val = str_replace("\r\n","\n",$val);
    $val = str_replace("\r"  ,"\n",$val);
    $xfdf .= "<field name='".htmlentities($key)."'>\n";
    $xfdf .= "<value>".htmlentities($val)."</value>\n";
    $xfdf .= "</field>\n";
  };
  // XFDF "Footer"
  $xfdf .= "</fields>";
  $xfdf .= "</xfdf>";
  file_put_contents($filename, $xfdf);
}

function json_values_create($filename, $fields)
{
    array_walk($fields, function (&$v, $k) {
        $v = (string) $v;
    });
  file_put_contents($filename, json_encode($fields));
}


/**
 * Rewrite a PDF's /Title metadata in place (via pdftk). Chrome's built-in PDF
 * viewer uses /Title as the default download filename for INLINE pdfs, which
 * overrides our Content-Disposition. Template-filled reports inherit the
 * template's own Title (e.g. the D-11 template carries "Check Request"), so we
 * rewrite it to the intended filename. No-op if pdftk fails or is missing.
 */
function dh_pdf_set_title($pdf_path, $title)
{
	$title = trim(preg_replace('/\s+/', ' ', (string) $title));
	if ($title === '' || !file_exists($pdf_path)) {
		return;
	}
	$info = tempnam(sys_get_temp_dir(), 'pdftitle');
	file_put_contents($info, "InfoBegin\nInfoKey: Title\nInfoValue: " . $title . "\n");
	$out = tempnam(sys_get_temp_dir(), 'pdftitled');
	exec('pdftk ' . escapeshellarg($pdf_path) . ' update_info_utf8 ' . escapeshellarg($info) . ' output ' . escapeshellarg($out) . ' 2>/dev/null');
	if (file_exists($out) && filesize($out) > 0) {
		rename($out, $pdf_path);
	}
	elseif (file_exists($out)) {
		unlink($out);
	}
	unlink($info);
}

/**
 * Echo already-generated PDF bytes to the browser with the correct /Title set.
 * Chrome's inline PDF viewer takes the DOWNLOAD name from Content-Disposition but
 * the PRINT (Save-as-PDF) name from the PDF /Title, falling back to the URL's last
 * path segment when /Title is empty. PDFs streamed straight from S3 (course PDF,
 * application PDF, clarification) carry no /Title, so print names them after the
 * numeric id in the URL. Write the bytes to a temp file, stamp /Title to match the
 * download name, stream, and clean up (stub + file). Callers still set their own
 * Content-Type/Content-Disposition headers. Degrades to a plain echo if the title
 * is empty or the temp write fails.
 */
function dh_pdf_echo_with_title($bytes, $title)
{
	if ($bytes === '' || $bytes === null) {
		return;
	}
	$title = trim(preg_replace('/\s+/', ' ', (string) $title));
	if ($title === '') {
		print $bytes;
		return;
	}
	// tempnam() makes a 0-byte stub; append .pdf and remove BOTH afterwards.
	$stub = tempnam(sys_get_temp_dir(), 'DIPI-TITLE');
	if ($stub === false) {
		print $bytes;
		return;
	}
	$tmp = $stub . '.pdf';
	if (file_put_contents($tmp, $bytes) === false) {
		@unlink($stub);
		print $bytes;
		return;
	}
	dh_pdf_set_title($tmp, $title);   // in-place; no-op if pdftk is unavailable
	readfile($tmp);
	@unlink($tmp);
	@unlink($stub);
}

function pdf_fill_form($fdf, $pdf, $out)
{
    global $user;
    $values_json = "";
	if (is_array($fdf))
	{
		$fdf_file = tempnam(sys_get_temp_dir(), gethostname());
		xfdf_create($fdf_file, $fdf);
        $values_json = $fdf_file."-json";
        json_values_create($values_json, $fdf);
	}
	else
		$fdf_file = $fdf;

  $tmp_out_file = tempnam(sys_get_temp_dir(), gethostname());
  //$fontfile = drupal_get_path('module', 'dh_manageapp').'/fonts/FreeMono.ttf';
  $fontfile = drupal_get_path('module', 'dh_manageapp').'/fonts/FreeMonoBold.ttf';
	$cmd = "pdftk $pdf fill_form $fdf_file output $tmp_out_file flatten replacement_font $fontfile";
	//drupal_set_message($cmd);
	//if ( $user->uid == 222 )
	//{
		$cmd = "cd /dhamma/scripts/dipi-automation && HOME=/dhamma/scripts/dipi-automation/cache /dhamma/scripts/dipi-automation/.venv/bin/python app.py --template ".DRUPAL_ROOT."/$pdf --values $values_json --outfile $tmp_out_file --delete-widgets ";
	//	watchdog("dipilala", $cmd);
	//}
    exec($cmd);
  $cmd = "/usr/bin/ps2pdf $tmp_out_file $out";
  exec($cmd);

	unlink( $fdf_file );
	//if ( $user->uid != 222 )
	//{
    unlink($fdf_file."-json");
    unlink( $tmp_out_file );
	//}
}

function create_d11_report_pdf( $course_id )
{
	$q = "select ce.c_name as 'CentreName', ce.c_id as 'CentreID', ce.c_address, ce.c_pincode, ce.c_state, ce.c_country, ci.c_name as 'City', c_phone, co.c_name as 'CourseName', c_start  from dh_course co left join dh_center ce on co.c_center=ce.c_id left join dh_city ci on ce.c_city=ci.c_id where co.c_id=$course_id";
	$course_det = db_query($q)->fetchAssoc();
	$temp = explode("/", $course_det['CourseName']);
	$centre_name = trim($temp[0]);
	$course_type = trim($temp[1]);
	$course_date = trim($temp[3]).' ('.$temp[2].')';
	$address = $course_det['c_address'].', '.$course_det['City'].', '.$course_det['c_state'].', '.$course_det['c_country'].' - '.$course_det['c_pincode'];
	$centre_id = $course_det['CentreID'];
	$t = explode("-", $course_det['c_start']);
	$year = $t[0];

	$q = "select ct_type, ct_group, t_code, CONCAT(t_f_name, ' ',t_l_name) as 't_name', t_gender from dh_course_teacher ct left join dh_teacher t on ct_teacher=t_id where ct_course='$course_id' and ct_status='Confirmed'";
	$t_hand = db_query($q);
	$teacher = array();
	while($t_r = $t_hand->fetchAssoc())
	{
		//$teacher[strtoupper($t_r['t_gender'])][$t_r['ct_group']] = $t_r;
		$teacher[strtoupper($t_r['t_gender'])][] = $t_r;
	}
	$q = "select a_type, a_gender, a_old, a_country, count(a_id) as 'tot' from dh_applicant where a_course=$course_id and a_attended=1 group by a_type, a_gender, a_old, a_country";
	$hand = db_query($q);
	$totals['STUDENT']['M'][0]['IN'] = $totals['STUDENT']['M'][1]['IN'] = $totals['STUDENT']['F'][0]['IN'] = $totals['STUDENT']['F'][1]['IN'] = 0;
	$totals['STUDENT']['M'][0]['NON-IN'] = $totals['STUDENT']['M'][1]['NON-IN'] = $totals['STUDENT']['F'][0]['NON-IN'] = $totals['STUDENT']['F'][1]['NON-IN'] = 0;
	$totals['SEVAK']['M'][1]['IN'] = $totals['SEVAK']['F'][1]['IN'] = $totals['SEVAK']['M'][1]['NON-IN'] = $totals['SEVAK']['F'][1]['NON-IN'] = 0;
	while( $row = $hand->fetchAssoc())
	{
		if ( in_array(strtoupper($row['a_country']), array('IN', '') ) )
			$totals[strtoupper($row['a_type'])][strtoupper($row['a_gender'])][$row['a_old']]['IN'] += $row['tot'];
		else
			$totals[strtoupper($row['a_type'])][strtoupper($row['a_gender'])][$row['a_old']]['NON-IN'] += $row['tot'];
	}

	$q = "select a_type, a_gender, a_old, a_country, count(a_id) as 'tot' from dh_applicant left join dh_applicant_attended on a_id=aa_applicant where a_course=$course_id and (aa_left=1 or a_status='LEFT') group by a_type, a_gender, a_old, a_country";
	$hand = db_query($q);
	$left['STUDENT']['M'][0]['IN'] = $left['STUDENT']['M'][1]['IN'] = $left['STUDENT']['F'][0]['IN'] = $left['STUDENT']['F'][1]['IN'] = 0;
	$left['STUDENT']['M'][0]['NON-IN'] = $left['STUDENT']['M'][1]['NON-IN'] = $left['STUDENT']['F'][0]['NON-IN'] = $left['STUDENT']['F'][1]['NON-IN'] = 0;
	$left['SEVAK']['M'][1]['IN'] = $left['SEVAK']['F'][1]['IN'] = $left['SEVAK']['M'][1]['NON-IN'] = $left['SEVAK']['F'][1]['NON-IN'] = 0;
	while( $row = $hand->fetchAssoc())
	{
		if ( in_array(strtoupper($row['a_country']), array('IN', '') ) )
			$left[strtoupper($row['a_type'])][strtoupper($row['a_gender'])][$row['a_old']]['IN'] += $row['tot'];
		else
			$left[strtoupper($row['a_type'])][strtoupper($row['a_gender'])][$row['a_old']]['NON-IN'] += $row['tot'];
	}

	$fields = array();
	$fields['cname'] = $centre_name;
	$fields['cnumber'] = 'NA';
	$fields['cdate'] = $course_date;
	$fields['ctype'] = $course_type;
	$fields['address'] = $address;
	$i = 1;
	foreach( $teacher['M'] as $t )
	{
		$fields['M'.$i] = $t['t_name'].' ('.$t['t_code'].') - '.$t['ct_type'];
		$i++;		
	}
	$i = 1;
	foreach( $teacher['F'] as $t )
	{
		$fields['F'.$i] = $t['t_name'].' ('.$t['t_code'].') - '.$t['ct_type'];
		$i++;		
	}

	$fields['IN1'] = $totals['STUDENT']['M'][0]['IN'];
	$fields['IO1'] = $totals['STUDENT']['M'][1]['IN'];
	$fields['FN1'] = $totals['STUDENT']['M'][0]['NON-IN'];
	$fields['FO1'] = $totals['STUDENT']['M'][1]['NON-IN'];
	$fields['DS1'] = $totals['SEVAK']['M'][1]['IN'] + $totals['SEVAK']['M'][1]['NON-IN'];
	$fields['T1'] = $totals['STUDENT']['M'][0]['IN'] + $totals['STUDENT']['M'][1]['IN'] + $totals['STUDENT']['M'][0]['NON-IN'] + $totals['STUDENT']['M'][1]['NON-IN'] + $totals['SEVAK']['M'][1]['IN'] + $totals['SEVAK']['M'][1]['NON-IN'];


	$fields['IN2'] = $totals['STUDENT']['F'][0]['IN'];
	$fields['IO2'] = $totals['STUDENT']['F'][1]['IN'];
	$fields['FN2'] = $totals['STUDENT']['F'][0]['NON-IN'];
	$fields['FO2'] = $totals['STUDENT']['F'][1]['NON-IN'];
	$fields['DS2'] = $totals['SEVAK']['F'][1]['IN'] + $totals['SEVAK']['F'][1]['NON-IN'];
	$fields['T2'] = $totals['STUDENT']['F'][0]['IN'] + $totals['STUDENT']['F'][1]['IN'] + $totals['STUDENT']['F'][0]['NON-IN'] + $totals['STUDENT']['F'][1]['NON-IN'] + $totals['SEVAK']['F'][1]['IN'] + $totals['SEVAK']['F'][1]['NON-IN'];


	$fields['IN3'] = $totals['STUDENT']['M'][0]['IN'] + $totals['STUDENT']['F'][0]['IN'];
	$fields['IO3'] = $totals['STUDENT']['M'][1]['IN'] + $totals['STUDENT']['F'][1]['IN'];
	$fields['FN3'] = $totals['STUDENT']['M'][0]['NON-IN'] + $totals['STUDENT']['F'][0]['NON-IN'];
	$fields['FO3'] = $totals['STUDENT']['M'][1]['NON-IN'] + $totals['STUDENT']['F'][1]['NON-IN'];
	$fields['DS3'] = $totals['SEVAK']['M'][1]['IN'] + $totals['SEVAK']['M'][1]['NON-IN'] + $totals['SEVAK']['F'][1]['IN'] + $totals['SEVAK']['F'][1]['NON-IN'];;
	$fields['T3'] = $totals['STUDENT']['M'][0]['IN'] + $totals['STUDENT']['F'][0]['IN'] + $totals['STUDENT']['M'][1]['IN'] + $totals['STUDENT']['F'][1]['IN'] + $totals['STUDENT']['M'][0]['NON-IN'] + $totals['STUDENT']['F'][0]['NON-IN'] + $totals['STUDENT']['M'][1]['NON-IN'] + $totals['STUDENT']['F'][1]['NON-IN'] + $totals['SEVAK']['M'][1]['IN'] + $totals['SEVAK']['M'][1]['NON-IN'] + $totals['SEVAK']['F'][1]['IN'] + $totals['SEVAK']['F'][1]['NON-IN'];


	$fields['IN4'] = $left['STUDENT']['M'][0]['IN'] + $left['STUDENT']['F'][0]['IN'];
	$fields['IO4'] = $left['STUDENT']['M'][1]['IN'] + $left['STUDENT']['F'][1]['IN'];
	$fields['FN4'] = $left['STUDENT']['M'][0]['NON-IN'] + $left['STUDENT']['F'][0]['NON-IN'];
	$fields['FO4'] = $left['STUDENT']['M'][1]['NON-IN'] + $left['STUDENT']['F'][1]['NON-IN'];
	$fields['DS4'] = $left['SEVAK']['M'][1]['IN'] + $left['SEVAK']['F'][1]['IN'] + $left['SEVAK']['M'][1]['NON-IN'] + $left['SEVAK']['F'][1]['NON-IN'];
	$fields['T4'] = $left['STUDENT']['M'][0]['IN'] + $left['STUDENT']['F'][0]['IN'] + $left['STUDENT']['M'][1]['IN'] + $left['STUDENT']['F'][1]['IN'] + $left['STUDENT']['M'][0]['NON-IN'] + $left['STUDENT']['F'][0]['NON-IN'] + $left['STUDENT']['M'][1]['NON-IN'] + $left['STUDENT']['F'][1]['NON-IN'] + $left['SEVAK']['M'][1]['IN'] + $left['SEVAK']['F'][1]['IN'] + $left['SEVAK']['M'][1]['NON-IN'] + $left['SEVAK']['F'][1]['NON-IN'];


	$template = drupal_get_path("module", "dh_manageapp")."/templates/report-d11-template.pdf";
	$uri = 'private://';
	$path= drupal_realpath($uri);
	$dir = $path."/reports/".$centre_id."/".$year;
	/*
	if (!is_dir($dir))
	{
		if (posix_getuid() == 0)
			posix_setuid(33);
		mkdir($dir, 0775, true);
	}
	*/	
	//$out_pdf = $dir."/report-Day11-".$course_id.".pdf";
	$d11_stub = tempnam("/var/dipi", "report-D11-");
	$out_pdf = $d11_stub."-".$course_id.".pdf";
	@unlink($d11_stub);   // drop the unused 0-byte tempnam stub
	$out_uri = $uri."/reports/".$centre_id."/".$year."/report-Day11-".$course_id.".pdf";
	pdf_fill_form($fields, $template, $out_pdf);

	// The D-11 template carries /Title "Check Request", which Chrome's inline PDF
	// viewer would use as the download filename instead of our Content-Disposition.
	// Rewrite it to the report name so the saved file follows the convention.
	dh_pdf_set_title($out_pdf, dh_course_file_basename($centre_id, $course_id, 'day11-report'));

	$ret = s3_put_file(variable_get('s3_bucket_name', ''), $out_pdf, str_replace("private:///", '', $out_uri) );
	if (!$ret['success'])
		watchdog('S3Pdf', $ret['message']);
	unlink($out_pdf);

	//chown($out_pdf, "www-data");
	//drupal_set_message($out_uri." called ");
	db_update('dh_course')->fields(array('c_uri' => $out_uri))->condition('c_id', $course_id)->execute();

	return str_replace("private:///", '', $out_uri);
}


/**
 * "None" is written many ways in the seva answer - 0, no, none, nil, na, - -
 * and every one of them except the exact string "0" is truthy in PHP, so a
 * plain truthiness test reads them all as "yes, I have served".
 * Returns true when the value carries no real answer.
 */
function seva_details_is_none($raw)
{
	$s = trim($raw);
	return ($s == '')
	    || preg_match('/^0+$/', $s)
	    || in_array(strtolower($s), array('no','none','na','n/a','nil','nill','non','nan','no.','nothing','-','.'));
}

function create_application_pdf( $application_id )
{
	$query = "select c.*, a.*, ac.*, ae.*, aa.*, TIMESTAMPDIFF( YEAR, a_dob, CURDATE() ) as 'Age', ci.c_name as 'City',td_val3, td_val1, al.*, st.s_name, cy.c_name as 'country'
        from dh_applicant a
        left join dh_course c on a.a_course=c.c_id
        left join dh_applicant_course ac on ac.ac_applicant=a.a_id
        left join dh_applicant_extra ae on ae.ae_applicant=a.a_id
        left join dh_applicant_attended aa on aa.aa_applicant=a.a_id
        left join dh_applicant_lc al on al.al_applicant=a.a_id
        left join dh_city ci on a_city=ci.c_id
        left join dh_state st on (a.a_state=st.s_code AND a.a_country=st.s_country)
        left join dh_country cy on (a.a_country=cy.c_code)
        left join dh_type_detail td on c.c_course_type=td.td_id where a_id='$application_id'";
	$row = db_query($query)->fetchAssoc(); 
	if ($row['City'] == '')
		$row['City'] = $row['a_city_str'];
	if ( strtolower($row['td_val3']) == 'lc')
	{
		$fields = map_application_fields_lc($row);
		$template = drupal_get_path("module", "dh_manageapp")."/templates/lc-applicant-template.pdf";
	}
	elseif ( $row['a_type'] == 'Sevak')
	{

		$fields = map_application_fields($row);
		/* An empty column is not the only way of saying "none". The answer comes
		   in as 0, no, none, nil, na or - at least as often, and every one of
		   those except the exact string "0" is truthy in PHP, so testing the
		   column alone ticked "has served before" on a form whose detail line
		   read "no". */
		if ( !seva_details_is_none($row['ae_seva_details']) )
		{
			$fields['seva_details'] = $row['ae_seva_details'];
			$fields['seva_yes'] = 'Yes';
		}
		else
			$fields['seva_no'] = 'Yes';

		unset($fields['psychological_yes']);
		unset($fields['psychological_no']);
		if ( $row['a_problem_mental'] || $row['a_problem_physical'])
		{
			$fields['psychological'] = $row['ae_desc_mental']."\n".$row['ae_desc_physical']."\n".$row['ae_desc_medication']; 
			$fields['psychological_yes'] = 'Yes';
		}
		else
			$fields['psychological_no'] = 'Yes';
			
		$template = drupal_get_path("module", "dh_manageapp")."/templates/seva-template.pdf";
	}

	elseif ( $row['td_val3'] == 'Teen' || $row['td_val3'] == 'Child')
	{

		$fields = map_application_fields($row);
		$fields['dad'] = $row['ae_father']; 	
		$fields['mom'] = $row['ae_mother'];
		$fields['Std'] = $row['ae_teen_std'];
		$fields['comp_course'] = $row['ae_parent_course']?'Yes':'No';

		if ($row['ae_ch_course'] == 1)
			$fields['ccc_yes'] = 'Yes';
		else
			$fields['ccc_no'] = 'Yes';

		$fields['ccc_detail'] = $row['ae_ch_course_detail'];

		if ($row['ae_ch_practice'] == 1)
			$fields['pana_yes'] = 'Yes';
		else
			$fields['pana_no'] = 'Yes';

		$fields['pana_detail'] = $row['ae_ch_practice_detail'];

		if ($row['td_val3'] == 'Teen')
		{
			$template = drupal_get_path("module", "dh_manageapp")."/templates/teenager-template.pdf";
		}
		elseif ($row['td_val3'] == 'Child')
		{
			$fields['extra'] = $row['a_extra'];
			$template = drupal_get_path("module", "dh_manageapp")."/templates/children-template.pdf";
		}
		
	}

	else
	{
		$fields = map_application_fields($row);
		/* Centres opt in to the 3-page layout under Centre > Registration Settings
		   ("Applicant PDF Layout"). Anything other than 1 - including a missing
		   settings row - keeps the original 2-page form, so nothing changes for a
		   centre until it chooses to switch. Field names are identical in both
		   templates, so map_application_fields() is the same either way. */
		$large = db_query("select cs_applicant_template from dh_center_setting where cs_center=:c",
			array(':c' => $row['a_center']))->fetchField();
		$tpl = ($large == 1) ? "applicant-template-3page.pdf" : "applicant-template.pdf";
		$template = drupal_get_path("module", "dh_manageapp")."/templates/".$tpl;
	}
	$uri = 'private://';
	$path= drupal_realpath($uri);
	$dir = $path."/applications/".$row['a_center']."/".$row['c_id'];
	/*
	if (!is_dir($dir))
	{
		if (posix_getuid() == 0)
			posix_setuid(33);
		mkdir($dir, 0775, true);		
	}*/
	//$out_pdf = $dir."/app-".$application_id.".pdf";
	$app_stub = tempnam("/var/dipi", "app-");
	$out_pdf = $app_stub."-".$application_id.".pdf";
	@unlink($app_stub);   // drop the unused 0-byte tempnam stub
	$out_uri = $uri."/applications/".$row['a_center']."/".$row['c_id']."/app-".$application_id.".pdf";
	pdf_fill_form($fields, $template, $out_pdf);
	if ($row['a_photo'] <> '')
	{
		$photo_path = str_replace("private://", $path."/", $row['a_photo'] );
		$photo_path = str_replace("private://", '', $row['a_photo'] );
		$ret = s3_get_file(variable_get('s3_bucket_name', ''), $photo_path, 'file');
		if (!$ret['success'])
			watchdog('S3Pdf', $ret['message']);
		$type = (strtoupper($row['td_val3']) == 'LC')?'LC':'GEN';
		exec("/dhamma/scripts/merge-img ".$ret['data']." $type $out_pdf");		
		unlink($ret['data']) ;
	}
	//chown($out_pdf, "www-data");
	//drupal_set_message($out_uri." called ");
	$ret = s3_put_file(variable_get('s3_bucket_name', ''), $out_pdf, str_replace("private:///", '', $out_uri) );
	if (!$ret['success'])
		watchdog('S3Pdf', $ret['message']);
	unlink($out_pdf);
	db_update('dh_applicant')->fields(array('a_uri' => $out_uri))->condition('a_id', $application_id)->execute();
	return $out_uri;
}

function map_application_fields($row)
{
	$fields = array();
	$temp = explode("/", $row['c_name']);
	$fields['centre'] = trim($temp[0]);
	if ( $row['aa_acco'] )
		$fields['acc'] = $row['aa_section']."-".$row['aa_acco'];
	if ( $row['aa_group'] )
		$fields['group'] = $row['aa_group'];

	$fields['conf'] = $row['a_conf_no'];
	$fields['age'] = $row['Age'];

	if ( $row['a_old'] )  $fields['Old Student'] = 'Yes'; else	$fields['New Student'] = 'Yes';

	$fields['From'] = $row['c_start']; 	$fields['To'] = $row['c_end'];
	if ($row['a_gender'] == 'M')  $fields['Male'] = 'Yes';	else  $fields['Female'] = 'Yes';

	$temp = explode("-", $row['a_dob']);	
	$fields['dd'] = $temp[2]; 	$fields['mm'] = $temp[1];	$fields['yyyy'] = $temp[0];

	$fields['First Name'] = $row['a_f_name']; 	$fields['Last Name'] = $row['a_l_name'];	$fields['Middle Name'] = $row['a_m_name'];
	$fields['Address'] = $row['a_address'].', '.$row['City'].', '.$row['s_name'].', '.$row['country']; 	$fields['pincode'] = $row['a_zip'];
	$fields['home'] = $row['a_phone_home']; 	$fields['work'] = $row['a_phone_office'];	$fields['mobile'] = dh_format_mobile($row['a_mob_country'], $row['a_phone_mobile']); 
	$fields['email'] = $row['a_email'];

	// One photo ID only: the first filled of Aadhaar, Passport, National ID, PAN gets
	// its box ticked and its number printed. The note under the ID boxes on the
	// application edit form states this order; keep the two in step.
	if ($row['a_aadhar']) { $fields['aadhar'] = 'Yes'; $fields['Photo ID'] = $row['a_aadhar']; }
	elseif ($row['a_passport']) { $fields['passport'] = 'Yes'; $fields['Photo ID'] = $row['a_passport']; }
	elseif ($row['a_voter_id']) { $fields['national id'] = 'Yes'; $fields['Photo ID'] = $row['a_voter_id']; }
	elseif ($row['a_pancard']) { $fields['pan card'] = 'Yes'; $fields['Photo ID'] = $row['a_pancard']; }
//	$fields['Photo ID'] = ''; 	

	$occupation = strtolower($row['a_occupation']);
	if ( $row['a_occupation_past'] )
	{
		$occupation = strtolower($row['a_occupation_past']);
		$fields['past'] = 'Yes';		
	}
	else
	 	$fields['present'] = 'Yes'; // Occupation
	// $arr_occ = array('doctor', 'lawyer', 'engineer', 'it', 'business', 'ca/acct.', 'ngo', 'student', 'defense', 'govt. (class-1)', 'govt. (class-2)', 'real estate', 'agriculture', 'teacher', 'politician' );
	// if ($occupation == 'doctor') $fields['Doctor'] = 'Yes';
	// if ($occupation == 'lawyer') $fields['lawyer'] = 'Yes';
	// if ($occupation == 'engineer') $fields['engg'] = 'Yes';
	// if ($occupation == 'it') $fields['it'] = 'Yes';
	// if ($occupation == 'business') $fields['bus'] = 'Yes';
	// if ($occupation == 'ca/acct.') $fields['ca'] = 'Yes';
	// if ($occupation == 'ngo') $fields['ngo'] = 'Yes';
	// if ($occupation == 'student') $fields['student'] = 'Yes';
	// if ($occupation == 'defense') $fields['defence'] = 'Yes';
	// if ($occupation == 'govt. (class-1)') $fields['class1'] = 'Yes';
	// if ($occupation == 'govt. (class-2)') $fields['class2'] = 'Yes';
	// if ($occupation == 'real estate') $fields['real est'] = 'Yes';
	// if ($occupation == 'agriculture') $fields['agri'] = 'Yes';
	// if ($occupation == 'teacher') $fields['teacher'] = 'Yes';
	// if ($occupation == 'politician') $fields['politician'] = 'Yes';
	// if ( ! in_array($occupation, $arr_occ) )
	// {
	// 	$fields['other'] = 'Yes';
	// 	$fields['Other occupation'] = $occupation;
	// }
    $fields['Other occupation'] = $occupation;
    $fields['Department'] = $row['a_department'];
    $fields['MentalState'] = $row['a_extra'];
    $fields['Learn'] = $row['a_learn_about_vip'];
    $fields['Reason'] = $row['a_purpose'];
    $fields['SpecialNeeds'] = $row['ae_desc_special_requirement'];

	$fields['Education'] = $row['a_education']; 	
	$fields['Name of Organization'] = $row['a_company'];		$fields['Designation'] = $row['a_designation'];

	$fields['spouse occupation'] = $row['a_occupation_relation'];
	if ($row['a_friend_family'])	
	{
		$fields['frnd_yes'] = 'Yes';
		$fields['friend or family'] = $row['a_friend_family_details'] ; // .'( '.$row['a_family_relation'].' )';
	}
	else
		$fields['frnd_no'] = 'Yes';	

	$fields['emergency contact info'] = $row['a_emergency_name'].'('.$row['a_emergency_relation'].') - '.$row['a_emergency_num'];

	//if ($row['a_lang_1']) $fields['hi_inter'] = 'Yes'; //else $fields['hi_none'] = 'Yes';	
	//$fields['hi_basic'] = ''; 		$fields['hi_exp'] = ''; 	

	//if ($row['a_lang_2']) $fields['eng_inter'] = 'Yes'; //else $fields['eng_none'] = 'Yes';
	//$fields['eng_basic'] = ''; 	  $fields['eng_exp'] = ''; 	

	$fields['lang1'] = $row['a_lang_1'];
	$fields['lang2'] = $row['a_lang_2'];
	$fields['lang3'] = $row['a_lang_3'];
	$fields['lang4'] = $row['a_lang_discourse'];

	if (strtolower($row['a_lang_1_level'])=='none')
		$fields['l1_none']='Yes';
	elseif (strtolower($row['a_lang_1_level'])=='basic')
		$fields['l1_basic']='Yes';
	elseif (strtolower($row['a_lang_1_level'])=='intermediate')
		$fields['l1_int']='Yes';
	elseif (strtolower($row['a_lang_1_level'])=='expert')
		$fields['l1_exp']='Yes';

	if (strtolower($row['a_lang_2_level'])=='none')
		$fields['l2_none']='Yes';
	elseif (strtolower($row['a_lang_2_level'])=='basic')
		$fields['l2_basic']='Yes';
	elseif (strtolower($row['a_lang_2_level'])=='intermediate')
		$fields['l2_int']='Yes';
	elseif (strtolower($row['a_lang_2_level'])=='expert')
		$fields['l2_exp']='Yes';

	if (strtolower($row['a_lang_3_level'])=='none')
		$fields['l3_none']='Yes';
	elseif (strtolower($row['a_lang_3_level'])=='basic')
		$fields['l3_basic']='Yes';
	elseif (strtolower($row['a_lang_3_level'])=='intermediate')
		$fields['l3_int']='Yes';
	elseif (strtolower($row['a_lang_3_level'])=='expert')
		$fields['l3_exp']='Yes';

	if (strtolower($row['a_lang_discourse_level'])=='none')
		$fields['l4_none']='Yes';
	elseif (strtolower($row['a_lang_discourse_level'])=='basic')
		$fields['l4_basic']='Yes';
	elseif (strtolower($row['a_lang_discourse_level'])=='intermediate')
		$fields['l4_int']='Yes';
	elseif (strtolower($row['a_lang_discourse_level'])=='expert')
		$fields['l4_exp']='Yes';

	if ($row['a_old'])
	{
		$fields['First Course Date'] = $row['ac_first_year'].'-'.$row['ac_first_month'].'-'.$row['ac_first_day']; 
		$fields['Location'] = $row['ac_first_location_str'];	$fields['Teachers'] = $row['ac_first_teacher_str'];

		$fields['Most Recent Course Sat  Date'] = $row['ac_last_year'].'-'.$row['ac_last_month'].'-'.$row['ac_last_day'];; 	
		$fields['Location_2'] = $row['ac_last_location_str'];	$fields['Teachers_2'] = $row['ac_last_teacher_str'];

		$fields['teen'] = $row['ac_teen'];

		$fields['10'] = $row['ac_10d'];		$fields['stp'] = $row['ac_stp'];	$fields['20'] = $row['ac_20d'];		$fields['spl'] = $row['ac_spl'];		
		$fields['tsc'] = $row['ac_tsc']; 	$fields['30'] = $row['ac_30d'];		$fields['45'] = $row['ac_45d'];		$fields['60'] = $row['ac_60d'];
		$fields['seva'] = $row['ac_service'];
		/* Which courses were served, not just how many. Only the 3-page layout
		   has a box for this; the other templates fed by this function simply
		   drop an unknown field, so they are unaffected. */
		if ( !seva_details_is_none($row['ae_seva_details']) )
			$fields['seva_details'] = $row['ae_seva_details'];
	}

	if ( $row['a_old'] )
	{
		if ($row['ac_practice_details'])
		{
			$fields['dailymed_yes'] = 'Yes';		
			$fields['If yes please give details how much time daily etc'] = $row['ac_practice_details'];
		}
		else
			$fields['dailymed_no'] = 'Yes'; 		
	}


	if ( $row['a_problem_physical'])
	{
		$fields['physical'] = $row['ae_desc_physical']; 	
		$fields['medical_yes'] = 'Yes';	
	}
	else
		$fields['medical_no'] = 'Yes';

	if ($row['a_medication'])
	{
		$fields['medication'] = $row['ae_desc_medication']; 	
		$fields['medication_yes'] = 'Yes';
	}
	else
		$fields['medication_no'] = 'Yes';

	if ( $row['a_problem_mental'])
	{
		$fields['psychological'] = $row['ae_desc_mental']; 
		$fields['psychological_yes'] = 'Yes';
	}
	else
		$fields['psychological_no'] = 'Yes';

	if ( $row['a_addiction_current'])
	{
		$fields['current use intoxicants'] = $row['ae_desc_addiction_current']; 	
		$fields['curr_alco_yes'] = 'Yes';	
	}
	else
		$fields['curr_alco_no'] = 'Yes';	
	
	if ( $row['a_addiction_past'])
	{
		$fields['addiction'] = $row['ae_desc_addiction_past'];
		$fields['alco_yes'] = 'Yes';
	}
	else
		$fields['alco_no'] = 'Yes';

	if ($row['ae_pregnant_detail'])
		$fields['Text1'] = $row['ae_pregnant_detail']; // Pregnancy

	if ( $row['a_other_technique'] || ($row['a_other_technique_old']))
	{
		$fields['meditation_yes'] = 'Yes'; 
		$fields['reiki'] = $row['ae_desc_other_technique'].' '.$row['ae_desc_other_technique_old'].' '.$row['ae_teach_other_details'];
	}
	else
		$fields['meditation_no'] = 'Yes'; 	

	//$fields['Signature'] = ''; 
	$fields['Date'] = $row['c_start'];	
	return $fields;

}


/**
 * al_last_lc_date is free text, and applicants use it inconsistently: ISO dates,
 * "2021/2" year-month, a bare year, and often a whole date range because a long
 * course has a start and an end. Only return a date for the formats that really
 * are one - anything else must not be guessed at.
 *
 * strtotime() cannot be used here: it reads a bare "2019" as a time of day and
 * silently returns today, which put a wrong gap on the applicant PDF.
 */
function parse_last_lc_date($raw, &$matched = null)
{
	/* collapse runs of whitespace so "May  2015" is still recognised */
	$raw = preg_replace('/\s+/', ' ', trim($raw));
	if ($raw == '')
		return false;
	/* '!' resets the unspecified parts, so a year-month lands on the 1st at 00:00.
	   Day-first is the local convention and is what the old strtotime() call
	   already produced for these, so 14/8/2019 stays 14 August. */
	$formats = array(
		/* year first, padded or not */
		'Y-m-d', 'Y/m/d', 'Y.m.d', 'Y-n-j', 'Y/n/j', 'Y.n.j',
		/* day first, four-digit year - listed before the two-digit forms so
		   1/05/2025 is never mistaken for a two-digit year */
		'd/m/Y', 'j/n/Y', 'j/m/Y', 'd-m-Y', 'j-n-Y', 'd.m.Y', 'j.n.Y',
		/* day first, two-digit year: 4-11-24, 15.12.25 */
		'd/m/y', 'j/n/y', 'd-m-y', 'j-n-y', 'd.m.y', 'j.n.y',
		/* named month with a day */
		'd M Y', 'j M Y', 'd F Y', 'j F Y', 'j M y', 'j F y',
		/* named month and year, either order: Feb/2017, 2025 Apr */
		'M Y', 'F Y', 'M/Y', 'F/Y', 'M-Y', 'F-Y',
		'Y M', 'Y F', 'Y/M', 'Y/F', 'Y-M', 'Y-F',
		/* year and month only, either order: 2019/08 and 08/2019. Year-first is
		   listed first so 2019/08 is never read as month 20. */
		'Y-m', 'Y/m', 'Y-n', 'Y/n',
		'm/Y', 'n/Y', 'm-Y', 'n-Y', 'm.Y', 'n.Y',
	);
	/* A dot straight after a month name is punctuation - "Nov.2023", "2022 Aug." -
	   unlike the dots in 15.12.25, which follow digits. Try that reading too. */
	$candidates = array($raw);
	$undotted = preg_replace('/\s+/', ' ', trim(preg_replace('/([A-Za-z])\./', '$1 ', $raw)));
	if ($undotted !== $raw)
		$candidates[] = $undotted;

	foreach ($candidates as $cand)
	{
		foreach ($formats as $fmt)
		{
			$d = DateTime::createFromFormat('!'.$fmt, $cand);
			/* case-insensitive so MAY 2015 matches as readily as May 2015 */
			if ($d && strcasecmp($d->format($fmt), $cand) === 0)
			{
				$matched = $fmt;
				return $d;
			}
		}
	}
	$matched = null;
	return false;
}

function map_application_fields_lc($row)
{
	$fields = array();
	$temp = explode("/", $row['c_name']);
	$fields['Centre Name'] = trim($temp[0]);
	if( strtolower($row['a_type']) == 'student' )
		$fields['Sit'] = 'Yes';
	else
		$fields['Serve'] = 'Yes';

	$fields['Conf No'] = $row['a_conf_no'];
	if ( $row['aa_acco'] )
		$fields['Acc No'] = $row['aa_section']."-".$row['aa_acco'];
	//$fields['form1[0].#subform[0].seat[0]'] = '';
	$fields['Cell No'] = $row['aa_cell'];

	$fields['Course Type'] = $row['td_val1'];

	$temp = explode("-", $row['c_start']); $temp1 = explode("-", $row['c_end']);
	$fields['Course Date'] = $temp[2].'/'.$temp[1].'/'.$temp[0].' To '.$temp1[2].'/'.$temp1[1].'/'.$temp1[0];
	$fields['Gender'] = ($row['a_gender'] == 'M')?'Male':'Female';
	$fields['Age'] = $row['Age'];
	$temp = explode("-", $row['a_dob']);	
	$fields['DOB'] = $temp[2].'/'.$temp[1].'/'.$temp[0];

	$fields['Full Name'] = $row['a_f_name'].' '.$row['a_m_name'].' '.$row['a_l_name'];
	$fields['Address'] = $row['a_address'].', '.$row['City'].', '.$row['s_name'].', '.$row['country'].' - '.$row['a_zip'];


	// One photo ID only: the first filled of Aadhaar, Passport, National ID, PAN gets
	// its box ticked and its number printed. The note under the ID boxes on the
	// application edit form states this order; keep the two in step.
	if ($row['a_aadhar']) { $fields['aadhar'] = 'Yes'; $fields['Photo ID'] = $row['a_aadhar']; }
	elseif ($row['a_passport']) { $fields['passport'] = 'Yes'; $fields['Photo ID'] = $row['a_passport']; }
	elseif ($row['a_voter_id']) { $fields['national id'] = 'Yes'; $fields['Photo ID'] = $row['a_voter_id']; }
	elseif ($row['a_pancard']) { $fields['pan card'] = 'Yes'; $fields['Photo ID'] = $row['a_pancard']; }

	$fields['Home'] = $row['a_phone_home']; 	
	$fields['Office'] = $row['a_phone_office'];	
	$fields['Mobile'] = dh_format_mobile($row['a_mob_country'], $row['a_phone_mobile']); 
	$fields['Email'] = $row['a_email'];

	$fields['Education'] = $row['a_education'];

	$occupation = strtolower($row['a_occupation']);
	if ( $row['a_occupation_past'] )
		$occupation = $row['a_occupation_past'];
	$fields['Occupation'] = $occupation;
	$fields['Designation'] = $row['a_designation'];
	$fields['Company Name'] = $row['a_company'];
	if ($row['al_at_year']) $fields['AT Year of Appointment'] = $row['al_at_year'];
	
	$fields['Ename'] = $row['a_emergency_name'];
	$fields['Erelation'] = $row['a_emergency_relation'];
	$fields['Emobile'] = $row['a_emergency_num'];
	
	if ($row['al_committed']) $fields['Committed Y'] = 'Yes'; else $fields['Committed N'] = 'Yes';
	if ($row['al_exclusive_2yrs']) $fields['Exclusive Y'] = 'Yes'; else $fields['Exclusive N'] = 'Yes';

	$fields['Dailypractice'] = $row['al_daily_practice_yrs'];
	$fields['practicedetails'] = $row['al_daily_practice_details'];

    $fields['committeddetails'] = $row['al_committed_details'];
    $fields['exclusivedetails'] = $row['al_exclusive_2yrs_details'];
    $fields['5preceptsdetails'] = $row['al_5_precepts_details'];
    $fields['ratcomment'] = $row['al_recommending_comments'];
    $fields['aatcomment'] = $row['al_area_at_comments'];

	if ($row['al_5_precepts']) $fields['5 Precepts Y'] = 'Yes'; else $fields['5 Precepts N'] = 'Yes';
	if ($row['al_sexual_misconduct']) $fields['Sexual Misconduct Y'] = 'Yes'; else $fields['Sexual Misconduct N'] = 'Yes';
	if ($row['al_intoxicants']) $fields['Intoxicants Y'] = 'Yes'; else $fields['Intoxicants N'] = 'Yes';
	//if ($row['al_requirements']) $fields['form1[0].#subform[0].pd11[0]'] = 'Yes'; else $fields['form1[0].#subform[0].pd12[0]'] = 'Yes';
	//$fields['form1[0].#subform[1].creqdetails[0]'] = $row['al_requirements_details'];

	$fields['First Location'] = $row['ac_first_location_str'];
	$fields['First Date'] = $row['ac_first_day'].'/'.$row['ac_first_month'].'/'.$row['ac_first_year'];
	$fields['First Teacher'] = $row['ac_first_teacher_str'];
	$fields['Last Location'] = $row['ac_last_location_str'];
	$fields['Last Date'] = $row['ac_last_day'].'/'.$row['ac_last_month'].'/'.$row['ac_last_year'];
	$fields['Last Teacher'] = $row['ac_last_teacher_str'];
	$fields['Last Course Type'] = $row['al_recent_sat_type'];
	$fields['Last LC Location'] = $row['al_last_lc_location'];
	$fields['Last LC Teacher'] = $row['al_last_lc_teacher'];
	$fields['Last LC Type'] = $row['al_last_lc_type'];	

	if ($row['al_last_lc_date'])
	{
		/* This used to reverse the components on '/', which only ever suited a
		   year-first date: 14/8/2019 came out as 2019/8/14, and a range like
		   "2018/05/04 to2018/06" as "06/04 to2018/05/2018". Format the parsed
		   date instead, and leave anything unparseable exactly as written. */
		$fmt = null;
		$last_lc = parse_last_lc_date($row['al_last_lc_date'], $fmt);
		if ($last_lc)
			/* keep the applicant's precision: no day given, no day shown */
			$fields['Last LC Date'] = $last_lc->format( strpbrk($fmt, 'dj') === false ? 'm/Y' : 'd/m/Y' );
		else
			$fields['Last LC Date'] = $row['al_last_lc_date'];
	}

    $fields['7DayTeen'] = $row['ac_teen'];
	$fields['10Day'] = $row['ac_10d'];
	$fields['STP'] = $row['ac_stp'];
	$fields['10Day SPL'] = $row['ac_spl'];
	$fields['20Day'] = $row['ac_20d'];
	$fields['30Day'] = $row['ac_30d'];
	$fields['45Day'] = $row['ac_45d'];
	$fields['60Day'] = $row['ac_60d'];
	$fields['TSC'] = $row['ac_tsc'];
	$fields['Dhamma Service'] = $row['ac_service'];
	/* al_served_other used to be joined on here: dhamma.org and the VRI-app wrote
	   it while DIPI's own form wrote ae_seva_details, so the answer arrived in one
	   of two columns depending on the route. It now lands in ae_seva_details from
	   every route, which is also the only one an operator can see and correct. */
	$fields['Other courses served'] = $row['ae_seva_details'];

	if (isset($row['al_10day_after_last_lc']) && !is_null($row['al_10day_after_last_lc']))
	{
		if ($row['al_10day_after_last_lc'])
			$fields['10 Day After LC Y'] = 'Yes';
		else
			$fields['10 Day After LC N'] = 'Yes';
	}
	else
	{
		if($row['td_val1'] == '30 Day Course' && ($row['ac_30d'] == 0 || $row['ac_30d'] == ''))
		{
			if ($row['al_recent_sat_type']=='10-Day')
				$fields['10 Day After LC Y'] = 'Yes';
			else
				$fields['10 Day After LC N'] = 'Yes';
		}

		if($row['td_val1'] == '45 Day Course' && ($row['ac_45d'] == 0 || $row['ac_45d'] == ''))
		{
			if ($row['al_recent_sat_type']=='10-Day')
				$fields['10 Day After LC Y'] = 'Yes';
			else
				$fields['10 Day After LC N'] = 'Yes';
		}
	}



	if($row['al_last_lc_type'] && $row['al_last_lc_date'])
	{
		$q = "select td_val2 from dh_type_detail where td_key=:td_key";
		$lc_days = db_query($q, array('td_key' => $row['al_last_lc_type']))->fetchField();
		if ($lc_days)
		{
			if ( ($last_lc = parse_last_lc_date($row['al_last_lc_date'])) !== false )
			{
				$last_lc_start_time = $last_lc->getTimestamp();
				$last_lc_end_time = $last_lc_start_time + ($lc_days*24*60*60);
				$current_lc_start_time = strtotime($row['c_start']);
				if ($current_lc_start_time > $last_lc_end_time)
				{
					$diff_days = round(($current_lc_start_time - $last_lc_end_time) / (60 * 60 * 24));
					$fields['gap'] = floor($diff_days / 30)." Months, ".($diff_days % 30)." Days";
				}
			}
		}
	}
	 
	if ($row['ae_pregnant_detail'])
		$fields['Pregnant'] = $row['ae_pregnant_detail']; // Pregnancy	 


	if ($row['al_relationship']) $fields['Relationship Y'] = 'Yes'; else $fields['Relationship N'] = 'Yes';
	if ($row['al_relationship'])
	{
		if ($row['al_relationship_lifelong']) $fields['Relationship Lifelong Y'] = 'Yes'; else $fields['Relationship Lifelong N'] = 'Yes';
		$fields['Spouse'] = $row['al_spouse_name'];
		if ($row['al_relation_harmonious']) $fields['Relation Harmonious Y'] = 'Yes'; else $fields['Relation Harmonious N'] = 'Yes';
		if ($row['al_spouse_approve']) $fields['Spouse Approve Y'] = 'Yes'; else $fields['Spouse Approve N'] = 'Yes';
		if ($row['al_spouse_meditator']) $fields['Spouse Meditator Y'] = 'Yes'; else $fields['Spouse Meditator N'] = 'Yes';
		if ($row['al_spouse_other_technique']) $fields['Spouse Other Tech Y'] = 'Yes'; else $fields['Spouse Other Tech N'] = 'Yes';

	}

	if ( $row['a_problem_physical'])
	{
		$fields['Physical Y'] = 'Yes';
		$fields['Physical Detail'] =  $row['ae_desc_physical']; 	
	}
	else
		$fields['Physical N'] = 'Yes';

	if ( $row['a_problem_mental'])
	{
		$fields['Mental Detail'] = $row['ae_desc_mental']; 
		$fields['Mental Y'] = 'Yes';
	}
	else
		$fields['Mental N'] = 'Yes';


	if ( $row['a_medication'])
	{
		$fields['Medication Detail'] = $row['ae_desc_medication']; 
		$fields['Medication Y'] = 'Yes';
	}
	else
		$fields['Medication N'] = 'Yes';


	if ( $row['al_left_course'])
	{
		$fields['Left Course Detail'] = $row['al_left_course_details']; 
		$fields['Left Course Y'] = 'Yes';
	}
	else
		$fields['Left Course N'] = 'Yes';


	if ( $row['al_reduce_practice'])
	{
		$fields['Reduce Practice Detail'] = $row['al_reduce_practice_details']; 
		$fields['Reduce Practice Y'] = 'Yes';
	}
	else
		$fields['Reduce Practice N'] = 'Yes';


	if ( $row['al_personal_tragedy'])
	{
		$fields['Tragedy Detail'] = $row['al_personal_tragedy_details']; 
		$fields['Tragedy Y'] = 'Yes';
	}
	else
		$fields['Tragedy N'] = 'Yes';


	if ( $row['al_difficulty'])
	{
		$fields['Difficulty Detail'] = $row['al_difficulty_details']; 
		$fields['Difficulty Y'] = 'Yes';
	}
	else
		$fields['Difficulty N'] = 'Yes';


	$fields['Special Req'] = $row['al_special_req_details']; 

	$fields['lang1'] = $row['a_lang_1'];
	$fields['l1_level'] = $row['a_lang_1_level'];
	$fields['lang2'] = $row['a_lang_2'];
	$fields['l2_level'] = $row['a_lang_2_level'];
	$fields['lang3'] = $row['a_lang_3'];
	$fields['l3_level'] = $row['a_lang_3_level'];
	$fields['Arrival'] = $row['al_arrival'];
	$temp = explode("-", $row['c_start']); 
	$fields['Date'] = $temp[2].'/'.$temp[1].'/'.$temp[0];
	$fields['lingo'] = $row['a_lang_discourse'];
	$fields['otherlingo'] = $row['a_langs'];
	$fields['R AT'] = "{$row['al_recommending']} ({$row['al_recommending_approved']})";
	$fields['A AT'] = "{$row['al_area_at']} ({$row['al_area_at_approved']})";

	return $fields;

}


