#include "igt.h"
#include "igt_sysfs.h"

typedef struct {
	int drm_fd;
	igt_display_t display;
	igt_output_t *output;
	igt_crtc_t *crtc;
	struct igt_fb fb;
} data_t;

static const drmModeModeInfo *pick_mode(igt_output_t *output, int dotclock)
{
	static drmModeModeInfo mode = {
		.clock = 297000,
		//.clock = 284000,
		//.clock = 234000,
		.hdisplay = 3840,
		.hsync_start = 4016,
		.hsync_end = 4104,
		.htotal = 4400,
		.vdisplay = 2160,
		.vsync_start = 2168,
		.vsync_end = 2178,
		.vtotal = 2250,
		.flags = DRM_MODE_FLAG_PHSYNC | DRM_MODE_FLAG_PVSYNC,
	};
	mode.clock = dotclock;

	return &mode;
}

static int cdclk_freq(igt_display_t *display)
{
	char buf[256] = {};
	int cdclk;
	int dir;

	dir = igt_debugfs_dir(display->drm_fd);
	igt_require_fd(dir);
	igt_debugfs_simple_read(dir, "i915_cdclk_info", buf, sizeof(buf));
	close(dir);
	if (*buf == '\0')
		return 0;

	if (sscanf(buf, "Current CD clock frequency: %d kHz", &cdclk) != 1)
		return 0;

	return cdclk;
}

static uint32_t fifo_underrun_count(igt_crtc_t *crtc)
{
	uint32_t count;
	int dir;

	dir = igt_crtc_debugfs_dir(crtc);
	count = igt_sysfs_get_u32(dir, "intel_cpu_fifo_underrun_count");
	close(dir);

	return count;
}

static void do_test(data_t *data, int dotclock)
{
	const drmModeModeInfo *mode;
	int sw, sh, dw, dh;
	igt_plane_t *plane;
	uint32_t flags = DRM_MODE_ATOMIC_ALLOW_MODESET;
	uint32_t underrun_count_pre;
	int cdclk_pre;

	mode = pick_mode(data->output, dotclock);
	igt_output_override_mode(data->output, mode);

	if (!data->fb.fb_id)
		igt_create_pattern_fb(data->drm_fd, mode->hdisplay, mode->vdisplay,
				      DRM_FORMAT_XRGB8888, DRM_FORMAT_MOD_LINEAR,
				      &data->fb);
	igt_output_set_crtc(data->output, data->crtc);
	plane = igt_output_get_plane_type(data->output,
					    DRM_PLANE_TYPE_PRIMARY);

	igt_plane_set_fb(plane, NULL);

	igt_display_try_commit_atomic(&data->display, flags, NULL);

	cdclk_pre = cdclk_freq(&data->display);

	sw = data->fb.width;
	sh = data->fb.height;

	dw = mode->hdisplay;
	dh = mode->vdisplay;

	plane = igt_output_get_plane_type(data->output,
					    DRM_PLANE_TYPE_PRIMARY);
	igt_plane_set_fb(plane, &data->fb);

	igt_fb_set_size(&data->fb, plane, sw, sh);

	igt_reset_fifo_underrun_reporting(data->drm_fd);
	underrun_count_pre = fifo_underrun_count(data->crtc);

	for (; dw >= 8; dw -= 8) {
		float hscale = (float)sw/dw;
		float vscale = (float)sh/dh;
		uint32_t underrun_count;
		int cdclk;

		igt_plane_set_size(plane, dw, dh);
		igt_plane_set_position(plane, mode->hdisplay-dw, mode->vdisplay-dh);

		if (igt_display_try_commit_atomic(&data->display, flags, NULL))
			break;

		cdclk = cdclk_freq(&data->display);
		if (cdclk_pre != cdclk) {
			igt_warn("cdclk changed %d -> %d\n",
				 cdclk_pre, cdclk);
			cdclk_pre = cdclk;
		}

		underrun_count = fifo_underrun_count(data->crtc);
		if (underrun_count_pre != underrun_count) {
			igt_info("cdclk %d dotclock %d hscale %f vscale %f %d %d\n",
				 cdclk, dotclock, hscale, vscale, dw, dh);
			break;
		}
	}
	if (dw < 8)
		igt_info("cdclk %d dotclock %d no underrun\n",
			 cdclk_pre, dotclock);
}

static void test(data_t *data)
{
	int dotclock_max = 192000 * 2;
	int dotclock_min = 192000/2;
	int dotclock_step = (dotclock_max - dotclock_min) / 64;

	for (int dotclock = dotclock_max; dotclock >= dotclock_min; dotclock -= dotclock_step)
		do_test(data, dotclock);

	igt_remove_fb(data->drm_fd, &data->fb);

	igt_output_set_crtc(data->output, NULL);
	igt_output_override_mode(data->output, NULL);
	igt_display_try_commit_atomic(&data->display, DRM_MODE_ATOMIC_ALLOW_MODESET, NULL);
}

static void run_test(data_t *data)
{
	for_each_crtc_with_single_output(&data->display, data->crtc, data->output) {
		if (output_is_internal_panel(data->output))
			continue;

		test(data);
		break;
	}
}

static data_t data;

int igt_simple_main()
{
	data.drm_fd = drm_open_driver_master(DRIVER_ANY);

	kmstest_set_vt_graphics_mode();

	igt_display_require(&data.display, data.drm_fd);

	run_test(&data);

	igt_display_fini(&data.display);
	drm_close_driver(data.drm_fd);
}
