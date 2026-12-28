// SPDX-License-Identifier: GPL-2.0-only
#include <linux/kthread.h>
#include <media/v4l2-device.h>
#include <media/v4l2-ioctl.h>
#include <media/v4l2-fh.h>
#include <media/videobuf2-v4l2.h>
#include <media/videobuf2-vmalloc.h>

struct vcbuf {
	struct vb2_v4l2_buffer vb;
	struct list_head list;
};

static const struct { u32 w, h; } vsizes[] = { { 640, 480 }, { 1280, 720 }, { 1280, 960 } };
static const struct v4l2_fract vivals[] = { { 1, 30 }, { 1, 15 }, { 2, 15 }, { 1, 5 } };

#define NVC 2

struct vcnode {
	struct video_device vdev;
	struct vb2_queue q;
	struct list_head bufs;
	struct v4l2_fract tpf;
	u32 w, h;
	int cam;
	bool reg;
};

static struct v4l2_device vc_v4l2;
static struct vcnode vc_node[NVC], *vc_act;
static int prep_cam = -1;
static u32 vstage_sz;
static DEFINE_MUTEX(vc_lock);
static DEFINE_MUTEX(vc_isp);
static int torch_on, torch_up;
static void torch_restore(void);
static int vtest;
module_param(vtest, int, 0644);
static int enc_cpu = 5;
module_param(enc_cpu, int, 0644);
static int vflip, hflip;
module_param_named(flip_v, vflip, int, 0644);
module_param_named(flip_h, hflip, int, 0644);

static void vc_flip_plane(u8 *p, int w, int h, bool v, bool hz)
{
	int x, y;
	u8 t;

	if (v)
		for (y = 0; y < h / 2; y++) {
			u8 *a = p + y * w, *b = p + (h - 1 - y) * w;

			for (x = 0; x < w; x++) {
				t = a[x]; a[x] = b[x]; b[x] = t;
			}
		}
	if (hz)
		for (y = 0; y < h; y++) {
			u8 *a = p + y * w;

			for (x = 0; x < w / 2; x++) {
				t = a[x]; a[x] = a[w - 1 - x]; a[w - 1 - x] = t;
			}
		}
}
static u64 vc_st_t, vc_st_scale, vc_st_enc;
static u32 vc_st_n;
static int vc_st_isp;
static DEFINE_SPINLOCK(vc_qlock);
static struct task_struct *vc_thread;
static u32 vc_w = 640, vc_h = 480, vc_seq;
static u8 *vc_y[NENC], *vc_u[NENC], *vc_v[NENC];
static struct jenc *vc_jenc[NENC];
static u32 vc_done_seq;
static DEFINE_SPINLOCK(vc_stlock);

static u32 vc_sizeimage(u32 w, u32 h)
{
	return w * h;
}

static void vc_pick(u32 *w, u32 *h)
{
	int i, best = 0;
	u32 bd = ~0u;

	for (i = 0; i < ARRAY_SIZE(vsizes); i++) {
		u32 d = abs((int)vsizes[i].w - (int)*w) + abs((int)vsizes[i].h - (int)*h);

		if (d < bd) {
			bd = d;
			best = i;
		}
	}
	*w = vsizes[best].w;
	*h = vsizes[best].h;
}

static void vc_fill_fmt(struct v4l2_pix_format *pix)
{
	vc_pick(&pix->width, &pix->height);
	pix->pixelformat = V4L2_PIX_FMT_MJPEG;
	pix->field = V4L2_FIELD_NONE;
	pix->bytesperline = 0;
	pix->sizeimage = vc_sizeimage(pix->width, pix->height);
	pix->colorspace = V4L2_COLORSPACE_JPEG;
	pix->ycbcr_enc = V4L2_YCBCR_ENC_DEFAULT;
	pix->quantization = V4L2_QUANTIZATION_DEFAULT;
	pix->xfer_func = V4L2_XFER_FUNC_DEFAULT;
	pix->flags = 0;
	pix->priv = 0;
}

static int vc_querycap(struct file *file, void *priv, struct v4l2_capability *cap)
{
	struct vcnode *v = video_drvdata(file);

	strscpy(cap->driver, "ip8cam", sizeof(cap->driver));
	strscpy(cap->card, v->cam ? "iPhone front camera" : "iPhone rear camera", sizeof(cap->card));
	strscpy(cap->bus_info, "platform:ip8cam", sizeof(cap->bus_info));
	return 0;
}

static int vc_enum_fmt(struct file *file, void *priv, struct v4l2_fmtdesc *f)
{
	if (f->index)
		return -EINVAL;
	f->pixelformat = V4L2_PIX_FMT_MJPEG;
	f->flags = V4L2_FMT_FLAG_COMPRESSED;
	return 0;
}

static int vc_g_fmt(struct file *file, void *priv, struct v4l2_format *f)
{
	struct vcnode *v = video_drvdata(file);

	f->fmt.pix.width = v->w;
	f->fmt.pix.height = v->h;
	vc_fill_fmt(&f->fmt.pix);
	return 0;
}

static int vc_try_fmt(struct file *file, void *priv, struct v4l2_format *f)
{
	vc_fill_fmt(&f->fmt.pix);
	return 0;
}

static int vc_s_fmt(struct file *file, void *priv, struct v4l2_format *f)
{
	struct vcnode *v = video_drvdata(file);

	if (vb2_is_busy(&v->q))
		return -EBUSY;
	vc_fill_fmt(&f->fmt.pix);
	v->w = f->fmt.pix.width;
	v->h = f->fmt.pix.height;
	return 0;
}

static int vc_enum_framesizes(struct file *file, void *priv, struct v4l2_frmsizeenum *fs)
{
	if (fs->pixel_format != V4L2_PIX_FMT_MJPEG || fs->index >= ARRAY_SIZE(vsizes))
		return -EINVAL;
	fs->type = V4L2_FRMSIZE_TYPE_DISCRETE;
	fs->discrete.width = vsizes[fs->index].w;
	fs->discrete.height = vsizes[fs->index].h;
	return 0;
}

static int vc_enum_frameintervals(struct file *file, void *priv, struct v4l2_frmivalenum *fi)
{
	u32 w = fi->width, h = fi->height;

	if (fi->pixel_format != V4L2_PIX_FMT_MJPEG || fi->index >= ARRAY_SIZE(vivals))
		return -EINVAL;
	vc_pick(&w, &h);
	if (w != fi->width || h != fi->height)
		return -EINVAL;
	fi->type = V4L2_FRMIVAL_TYPE_DISCRETE;
	fi->discrete = vivals[fi->index];
	return 0;
}

static int vc_g_parm(struct file *file, void *priv, struct v4l2_streamparm *a)
{
	struct vcnode *v = video_drvdata(file);

	if (a->type != V4L2_BUF_TYPE_VIDEO_CAPTURE)
		return -EINVAL;
	memset(&a->parm.capture, 0, sizeof(a->parm.capture));
	a->parm.capture.capability = V4L2_CAP_TIMEPERFRAME;
	a->parm.capture.timeperframe = v->tpf;
	a->parm.capture.readbuffers = 2;
	return 0;
}

static int vc_s_parm(struct file *file, void *priv, struct v4l2_streamparm *a)
{
	struct vcnode *v = video_drvdata(file);
	struct v4l2_fract t;

	if (a->type != V4L2_BUF_TYPE_VIDEO_CAPTURE)
		return -EINVAL;
	t = a->parm.capture.timeperframe;
	if (t.numerator && t.denominator)
		v->tpf = t;
	return vc_g_parm(file, priv, a);
}

static int vc_enum_input(struct file *file, void *priv, struct v4l2_input *in)
{
	if (in->index)
		return -EINVAL;
	strscpy(in->name, "Camera", sizeof(in->name));
	in->type = V4L2_INPUT_TYPE_CAMERA;
	return 0;
}

static int vc_g_input(struct file *file, void *priv, unsigned int *i)
{
	*i = 0;
	return 0;
}

static int vc_s_input(struct file *file, void *priv, unsigned int i)
{
	return i ? -EINVAL : 0;
}

static const struct v4l2_ioctl_ops vc_ioctl_ops = {
	.vidioc_querycap = vc_querycap,
	.vidioc_enum_fmt_vid_cap = vc_enum_fmt,
	.vidioc_g_fmt_vid_cap = vc_g_fmt,
	.vidioc_s_fmt_vid_cap = vc_s_fmt,
	.vidioc_try_fmt_vid_cap = vc_try_fmt,
	.vidioc_enum_framesizes = vc_enum_framesizes,
	.vidioc_enum_frameintervals = vc_enum_frameintervals,
	.vidioc_g_parm = vc_g_parm,
	.vidioc_s_parm = vc_s_parm,
	.vidioc_enum_input = vc_enum_input,
	.vidioc_g_input = vc_g_input,
	.vidioc_s_input = vc_s_input,
	.vidioc_reqbufs = vb2_ioctl_reqbufs,
	.vidioc_create_bufs = vb2_ioctl_create_bufs,
	.vidioc_prepare_buf = vb2_ioctl_prepare_buf,
	.vidioc_querybuf = vb2_ioctl_querybuf,
	.vidioc_qbuf = vb2_ioctl_qbuf,
	.vidioc_dqbuf = vb2_ioctl_dqbuf,
	.vidioc_expbuf = vb2_ioctl_expbuf,
	.vidioc_streamon = vb2_ioctl_streamon,
	.vidioc_streamoff = vb2_ioctl_streamoff,
};

static const struct v4l2_file_operations vc_fops = {
	.owner = THIS_MODULE,
	.open = v4l2_fh_open,
	.release = vb2_fop_release,
	.unlocked_ioctl = video_ioctl2,
	.mmap = vb2_fop_mmap,
	.poll = vb2_fop_poll,
	.read = vb2_fop_read,
};

static void vc_crop(u32 w, u32 h, int *cx, int *cy, int *cw, int *ch)
{
	int real_h = s_h * s_vmul;

	if ((u64)w * real_h > (u64)h * s_w) {
		*cw = s_w;
		*cx = 0;
		*ch = (int)((u64)s_w * h / w / s_vmul);
		*cy = (s_h - *ch) / 2;
	} else {
		*ch = s_h;
		*cy = 0;
		*cw = (int)((u64)real_h * w / h);
		*cx = (s_w - *cw) / 2;
	}
}

static void vc_deliver(int k)
{
	u8 *py = vc_y[k], *pu = vc_u[k], *pv = vc_v[k];
	u32 myseq = vfseq[k];
	int w;
	struct vcbuf *b = NULL;
	unsigned long fl;
	int cx, cy, cw, ch;
	u32 n;
	u64 t0, t1, t2;

	spin_lock_irqsave(&vc_qlock, fl);
	if (vc_act && !list_empty(&vc_act->bufs)) {
		b = list_first_entry(&vc_act->bufs, struct vcbuf, list);
		list_del(&b->list);
	}
	spin_unlock_irqrestore(&vc_qlock, fl);
	if (!b) {
		for (w = 0; w < 2000 && READ_ONCE(vc_done_seq) != myseq && !kthread_should_stop(); w++)
			usleep_range(100, 200);
		WRITE_ONCE(vc_done_seq, myseq + 1);
		return;
	}
	vc_crop(vc_w, vc_h, &cx, &cy, &cw, &ch);
	t0 = ktime_get_ns();
	nv12_scale(vstage[k], s_stride, s_h, cx, cy, cw, ch, py, pu, pv, vc_w, vc_h);
	if (vflip || hflip) {
		vc_flip_plane(py, vc_w, vc_h, vflip, hflip);
		vc_flip_plane(pu, vc_w / 2, vc_h / 2, vflip, hflip);
		vc_flip_plane(pv, vc_w / 2, vc_h / 2, vflip, hflip);
	}
	if (vtest) {
		static const u8 bars[8][3] = { {235,128,128}, {210,16,146}, {170,166,16}, {145,54,34},
					       {106,202,222}, {81,90,240}, {41,240,110}, {16,128,128} };
		int x, y;

		for (y = 0; y < vc_h; y++)
			for (x = 0; x < vc_w; x++)
				py[y * vc_w + x] = bars[x * 8 / vc_w][0];
		for (y = 0; y < vc_h / 2; y++)
			for (x = 0; x < vc_w / 2; x++) {
				pu[y * (vc_w / 2) + x] = bars[x * 16 / vc_w][1];
				pv[y * (vc_w / 2) + x] = bars[x * 16 / vc_w][2];
			}
	}
	t1 = ktime_get_ns();
	n = jpeg_encode(vc_jenc[k], py, pu, pv, vc_w, vc_h, vb2_plane_vaddr(&b->vb.vb2_buf, 0),
			vb2_plane_size(&b->vb.vb2_buf, 0));
	t2 = ktime_get_ns();
	spin_lock(&vc_stlock);
	vc_st_scale += t1 - t0;
	vc_st_enc += t2 - t1;
	vc_st_n++;
	if (t2 - vc_st_t > NSEC_PER_SEC * 3) {
		if (vc_st_t)
			pr_info("ispprobe: 3s: isp %d frames, sent %u, scale %llu us, jpeg %llu us, %u bytes\n",
				nframes - vc_st_isp, vc_st_n, vc_st_scale / 1000 / vc_st_n, vc_st_enc / 1000 / vc_st_n, n);
		vc_st_t = t2;
		vc_st_isp = nframes;
		vc_st_n = 0;
		vc_st_scale = vc_st_enc = 0;
	}
	spin_unlock(&vc_stlock);
	for (w = 0; w < 2000 && READ_ONCE(vc_done_seq) != myseq && !kthread_should_stop(); w++)
		usleep_range(100, 200);
	vb2_set_plane_payload(&b->vb.vb2_buf, 0, n);
	b->vb.vb2_buf.timestamp = ktime_get_ns();
	b->vb.sequence = vc_seq++;
	b->vb.field = V4L2_FIELD_NONE;
	vb2_buffer_done(&b->vb.vb2_buf, n ? VB2_BUF_STATE_DONE : VB2_BUF_STATE_ERROR);
	WRITE_ONCE(vc_done_seq, myseq + 1);
}

static int vc_thread_fn(void *arg)
{
	while (!kthread_should_stop()) {
		mutex_lock(&vc_isp);
		service();
		stream_recycle();
		mutex_unlock(&vc_isp);
		usleep_range(1000, 2000);
	}
	return 0;
}

static struct task_struct *vc_enc_thread[NENC];

static int vc_enc_fn(void *arg)
{
	int k = (long)arg;

	while (!kthread_should_stop()) {
		if (smp_load_acquire(&vframe_ready[k])) {
			smp_rmb();
			vc_deliver(k);
			smp_wmb();
			smp_store_release(&vframe_ready[k], 0);
		} else {
			usleep_range(1000, 2000);
		}
	}
	return 0;
}

static void vc_enc_stop(void)
{
	int k;

	for (k = 0; k < NENC; k++)
		if (vc_enc_thread[k]) {
			kthread_stop(vc_enc_thread[k]);
			vc_enc_thread[k] = NULL;
		}
}

static void vc_bufs_free(void)
{
	int k;

	for (k = 0; k < NENC; k++) {
		vfree(vc_y[k]); vfree(vc_u[k]); vfree(vc_v[k]);
		vc_y[k] = vc_u[k] = vc_v[k] = NULL;
		vframe_ready[k] = 0;
	}
}

static void vc_return_all(struct vcnode *v, enum vb2_buffer_state st)
{
	struct vcbuf *b, *t;
	unsigned long fl;

	spin_lock_irqsave(&vc_qlock, fl);
	list_for_each_entry_safe(b, t, &v->bufs, list) {
		list_del(&b->list);
		vb2_buffer_done(&b->vb.vb2_buf, st);
	}
	spin_unlock_irqrestore(&vc_qlock, fl);
}

static int vc_queue_setup(struct vb2_queue *q, unsigned int *nb, unsigned int *np,
			  unsigned int sizes[], struct device *alloc_devs[])
{
	struct vcnode *v = vb2_get_drv_priv(q);
	u32 sz = vc_sizeimage(v->w, v->h);

	if (*np)
		return sizes[0] < sz ? -EINVAL : 0;
	*np = 1;
	sizes[0] = sz;
	return 0;
}

static int vc_buf_prepare(struct vb2_buffer *vb)
{
	struct vcnode *v = vb2_get_drv_priv(vb->vb2_queue);

	return vb2_plane_size(vb, 0) < vc_sizeimage(v->w, v->h) ? -EINVAL : 0;
}

static void vc_buf_queue(struct vb2_buffer *vb)
{
	struct vcbuf *b = container_of(to_vb2_v4l2_buffer(vb), struct vcbuf, vb);
	struct vcnode *v = vb2_get_drv_priv(vb->vb2_queue);
	unsigned long fl;

	spin_lock_irqsave(&vc_qlock, fl);
	list_add_tail(&b->list, &v->bufs);
	spin_unlock_irqrestore(&vc_qlock, fl);
}

static int vstage_fit(void)
{
	u32 sz = s_stride * s_h * 3 / 2;
	int k;

	if (sz <= vstage_sz)
		return 0;
	vstage_sz = 0;
	for (k = 0; k < NENC; k++) {
		vfree(vstage[k]);
		vstage[k] = vmalloc(sz);
		if (!vstage[k])
			return -ENOMEM;
	}
	vstage_sz = sz;
	return 0;
}

static int vc_start(struct vb2_queue *q, unsigned int count)
{
	struct vcnode *v = vb2_get_drv_priv(q);
	int ret;
	int k;

	if (vc_act) {
		vc_return_all(v, VB2_BUF_STATE_QUEUED);
		return -EBUSY;
	}
	vc_act = v;
	vc_w = v->w;
	vc_h = v->h;
	for (k = 0; k < NENC; k++) {
		vc_y[k] = vmalloc(vc_w * vc_h);
		vc_u[k] = vmalloc(vc_w * vc_h / 4);
		vc_v[k] = vmalloc(vc_w * vc_h / 4);
		vframe_ready[k] = 0;
		if (!vc_y[k] || !vc_u[k] || !vc_v[k]) {
			ret = -ENOMEM;
			goto fail;
		}
	}
	vc_seq = 0;
	vcap_seq = 0;
	vc_done_seq = 0;
	mutex_lock(&vc_isp);
	if (isp_live && prep_cam != v->cam)
		isp_shutdown();
	cam = v->cam;
	ret = isp_live ? 0 : isp_bringup();
	if (!ret)
		ret = vstage_fit();
	if (!ret && (s_w * 2 < vc_w || !s_h))
		ret = -EIO;
	if (!ret) {
		vstreaming = 1;
		ret = stream_start();
	}
	if (!ret)
		torch_restore();
	else if (isp_live)
		isp_shutdown();
	if (ret)
		torch_on = 0;
	mutex_unlock(&vc_isp);
	if (ret)
		goto fail;
	for (k = 0; k < NENC; k++) {
		int cpu = enc_cpu - k;

		vc_enc_thread[k] = kthread_create(vc_enc_fn, (void *)(long)k, "ip8enc%d", k);
		if (IS_ERR(vc_enc_thread[k])) {
			vc_enc_thread[k] = NULL;
			continue;
		}
		if (enc_cpu >= 0 && cpu >= 0 && cpu_online(cpu))
			kthread_bind(vc_enc_thread[k], cpu);
		set_user_nice(vc_enc_thread[k], -10);
		wake_up_process(vc_enc_thread[k]);
	}
	vc_thread = kthread_run(vc_thread_fn, NULL, "ip8cam");
	if (IS_ERR(vc_thread)) {
		ret = PTR_ERR(vc_thread);
		vc_thread = NULL;
		vc_enc_stop();
		mutex_lock(&vc_isp);
		stream_stop();
		if (idle_off && !torch_on)
			isp_shutdown();
		else if (torch_on)
			torch_up = 1;
		mutex_unlock(&vc_isp);
		goto fail;
	}
	pr_info("ispprobe: v4l2 cam %d stream on %ux%u\n", cam, vc_w, vc_h);
	return 0;
fail:
	vstreaming = 0;
	vc_enc_stop();
	vc_bufs_free();
	vc_act = NULL;
	vc_return_all(v, VB2_BUF_STATE_QUEUED);
	return ret;
}

static void vc_stop(struct vb2_queue *q)
{
	struct vcnode *v = vb2_get_drv_priv(q);

	if (vc_thread) {
		kthread_stop(vc_thread);
		vc_thread = NULL;
	}
	vc_enc_stop();
	vstreaming = 0;
	mutex_lock(&vc_isp);
	if (isp_live) {
		stream_stop();
		if (idle_off && !torch_on)
			isp_shutdown();
		else if (torch_on)
			torch_up = 1;
	}
	mutex_unlock(&vc_isp);
	vc_act = NULL;
	vc_return_all(v, VB2_BUF_STATE_ERROR);
	vc_bufs_free();
	pr_info("ispprobe: v4l2 stream off, %u frames\n", vc_seq);
}

static const struct vb2_ops vc_qops = {
	.queue_setup = vc_queue_setup,
	.buf_prepare = vc_buf_prepare,
	.buf_queue = vc_buf_queue,
	.start_streaming = vc_start,
	.stop_streaming = vc_stop,
};

static void vc_vdev_release(struct video_device *vd)
{
}

static void vcam_unregister(void)
{
	int k;

	for (k = 0; k < NVC; k++)
		if (vc_node[k].reg) {
			video_unregister_device(&vc_node[k].vdev);
			vc_node[k].reg = false;
		}
	v4l2_device_unregister(&vc_v4l2);
	for (k = 0; k < NENC; k++) {
		vfree(vstage[k]);
		vstage[k] = NULL;
		kfree(vc_jenc[k]);
		vc_jenc[k] = NULL;
	}
	vstage_sz = 0;
}

static int vcam_register(void)
{
	static const int cams[NVC] = { 0, 2 };
	int ret;
	int k;

	for (k = 0; k < NENC; k++) {
		vc_jenc[k] = kzalloc(sizeof(*vc_jenc[k]), GFP_KERNEL);
		if (!vc_jenc[k])
			return -ENOMEM;
		jenc_init(vc_jenc[k], 85);
	}
	lut_init();
	strscpy(vc_v4l2.name, "ip8cam", sizeof(vc_v4l2.name));
	ret = v4l2_device_register(dev, &vc_v4l2);
	if (ret)
		return ret;
	for (k = 0; k < NVC; k++) {
		struct vcnode *v = &vc_node[k];
		struct vb2_queue *q = &v->q;

		INIT_LIST_HEAD(&v->bufs);
		v->cam = cams[k];
		v->w = 640;
		v->h = 480;
		v->tpf = vivals[0];
		q->type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
		q->io_modes = VB2_MMAP | VB2_READ;
		q->drv_priv = v;
		q->buf_struct_size = sizeof(struct vcbuf);
		q->ops = &vc_qops;
		q->mem_ops = &vb2_vmalloc_memops;
		q->timestamp_flags = V4L2_BUF_FLAG_TIMESTAMP_MONOTONIC;
		q->min_queued_buffers = 1;
		q->lock = &vc_lock;
		q->dev = dev;
		ret = vb2_queue_init(q);
		if (ret)
			goto err;
		strscpy(v->vdev.name, k ? "ip8cam front" : "ip8cam rear", sizeof(v->vdev.name));
		v->vdev.v4l2_dev = &vc_v4l2;
		v->vdev.fops = &vc_fops;
		v->vdev.ioctl_ops = &vc_ioctl_ops;
		v->vdev.release = vc_vdev_release;
		v->vdev.lock = &vc_lock;
		v->vdev.queue = q;
		v->vdev.device_caps = V4L2_CAP_VIDEO_CAPTURE | V4L2_CAP_STREAMING | V4L2_CAP_READWRITE;
		video_set_drvdata(&v->vdev, v);
		ret = video_register_device(&v->vdev, VFL_TYPE_VIDEO, k);
		if (ret)
			goto err;
		v->reg = true;
		pr_info("ispprobe: registered %s cam %d\n", video_device_node_name(&v->vdev), v->cam);
	}
	return 0;
err:
	vcam_unregister();
	return ret;
}
