#!/usr/bin/gawk -f

function ceil(x) {
	return int(x) + (x > int(x));
}

/no underrun/ {
	next;
}

/^cdclk/ {
	cdclk = $2;
	dotclock = $4;
	hscale = $6;

	hscale2x = 2.0 * hscale;
	hscale2x_int = int(hscale2x);
	hscale2x_frac = hscale2x - hscale2x_int;
	hscale2x_frac_unit = 1.0 / (ceil(1.0 / hscale2x_frac));

	hscale_int = int(hscale);
	hscale_frac = hscale - hscale_int;

	hscale_1_0     = hscale;
	hscale_unit    = hscale2x_int / 2.0 + hscale2x_frac_unit;
	hscale_2_0     = hscale2x_int / 2.0 + hscale2x_frac;
	hscale_custom  = hscale_int + 2.0 * hscale_frac;

	min_cdclk_1_0  = dotclock * hscale / 2.0;
	min_cdclk_unit = dotclock * hscale_unit / 2.0;
	min_cdclk_2_0  = dotclock * hscale_2_0 / 2.0;
	min_cdclk_custom = dotclock * hscale_custom / 2.0;

	min_cdclk_noscale = dotclock / 2.0;

	printf("cdclk %d dotclock %d min_cdclk_noscale %d hscale(1.0) %f min_cdclk(1.0) %d hscale(unit) %f min_cdclk(unit) %d hscale(2.0) %f min_cdclk(2.0) %d hscale(custom) %f min_cdclk(custom) %d\n",
	       cdclk, dotclock, min_cdclk_noscale,
	       hscale_1_0, min_cdclk_1_0,
	       hscale_unit, min_cdclk_unit,
	       hscale_2_0, min_cdclk_2_0,
	       hscale_custom, min_cdclk_custom);
}
