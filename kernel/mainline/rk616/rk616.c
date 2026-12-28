// SPDX-License-Identifier: GPL-2.0
/*
 * HDMI output of the Rockchip RK616 (display bridge and codec on I2C).
 *
 * Route used: SoC RGB output -> LCD0 port -> VIF0 (clocked by PLL0) -> HDMI.
 * The HDMI block is the same design as in drivers/gpu/drm/rockchip/inno_hdmi.c.
 * Register sequences follow Rockchip's 3.0 drivers (rk616-core.c, rk616-vif.c,
 * rk616_hdmi_hw.c). No sound, HDCP or CEC.
 */
#include <linux/clk.h>
#include <linux/delay.h>
#include <linux/gpio/consumer.h>
#include <linux/hdmi.h>
#include <linux/i2c.h>
#include <linux/module.h>
#include <linux/mutex.h>
#include <linux/of.h>
#include <linux/regmap.h>
#include <linux/version.h>

#include <drm/drm_atomic.h>
#include <drm/drm_atomic_helper.h>
#include <drm/drm_atomic_state_helper.h>
#include <drm/drm_bridge.h>
#include <drm/drm_connector.h>
#include <drm/drm_edid.h>

/* Renamed between 6.18 and 7.4; the versions in between were not checked */
#if LINUX_VERSION_CODE >= KERNEL_VERSION(7, 0, 0)
#define drm_atomic_state drm_atomic_commit
#define atomic_reset atomic_create_state
#define drm_atomic_helper_bridge_reset drm_atomic_helper_bridge_create_state
#endif

/* Registers with a write mask in the upper half */
#define HIWORD(mask, val)	(((mask) << 16) | (val))

#define VIF0_REG0		0x00
#define  VIF_EN			BIT(0)
#define  VIF_DDR_BITS		GENMASK(3, 1)
#define VIF0_REG1		0x04
#define VIF0_REG2		0x08
#define VIF0_REG3		0x0c
#define VIF0_REG4		0x10
#define VIF0_REG5		0x14
#define SCL_REG0		0x30
#define CLKSEL0			0x58
#define CLKSEL1			0x5c
#define CODEC_DIV		0x60
#define CLKSEL2			0x64
#define  HDMI_IN_MASK		GENMASK(13, 12)
#define  HDMI_IN_VIF0		(2 << 12)
#define  VIF1_CLK_BYPASS	BIT(7)
#define  VIF0_CLK_GATE		BIT(2)
#define  VIF0_CLK_BYPASS	BIT(1)
#define  VIF0_CLKIN_PLL1	BIT(0)
#define PLL0_CON0		0x68
#define  PLL_BYPASS		BIT(15)
#define PLL0_CON1		0x6c
#define  PLL_LOCK		BIT(15)
#define  PLL_PWR_DN		BIT(10)
#define  PLL_INT_MODE		BIT(9)
#define PLL0_CON2		0x70
#define PLL1_CON0		0x74
#define IO_CON0			0x88
#define  VIF0_SYNC_EN		BIT(14)
#define CFGMISC			0x9c		/* no write mask */
#define  HDMI_POL_MASK		GENMASK(15, 14)
#define  HDMI_CLK_MASK		GENMASK(13, 12)
#define  HDMI_CLK_VIF0		(2 << 12)

#define HDMI(reg)		(0x400 + (reg) * 4)
#define HDMI_SYS_CTRL		HDMI(0x00)
#define  SYS_NOT_RST_ANALOG	BIT(6)
#define  SYS_NOT_RST_DIGITAL	BIT(5)
#define  SYS_REG_CLK_INV	BIT(4)
#define  SYS_REG_CLK_SYS	BIT(2)
#define  SYS_PWR_OFF		BIT(1)
#define  SYS_INT_POL_HIGH	BIT(0)
#define HDMI_VIDEO1		HDMI(0x01)
#define HDMI_VIDEO2		HDMI(0x02)
#define HDMI_VIDEO3		HDMI(0x04)
#define HDMI_AV_MUTE		HDMI(0x05)
#define HDMI_TIMING_CTL		HDMI(0x08)
#define HDMI_DDC_FREQ_L		HDMI(0x4b)
#define HDMI_DDC_FREQ_H		HDMI(0x4c)
#define HDMI_EDID_SEGMENT	HDMI(0x4d)
#define HDMI_EDID_WORD		HDMI(0x4e)
#define HDMI_EDID_FIFO_OFF	HDMI(0x4f)
#define HDMI_EDID_FIFO		HDMI(0x50)
#define HDMI_HDCP_CTRL		HDMI(0x52)
#define HDMI_PACKET_INDEX	HDMI(0x9f)
#define HDMI_PACKET		HDMI(0xa0)
#define HDMI_INT_MASK1		HDMI(0xc0)
#define HDMI_INT_STATUS1	HDMI(0xc1)
#define  INT_HOTPLUG		BIT(7)
#define  INT_EDID_READY		BIT(2)
#define HDMI_STATUS		HDMI(0xc8)
#define  STATUS_HOTPLUG		BIT(7)
#define HDMI_PHY_SYNC		HDMI(0xce)
#define HDMI_PHY_SYS_CTL	HDMI(0xe0)
#define HDMI_PHY_CHG_PWR	HDMI(0xe1)
#define HDMI_PHY_DRIVER		HDMI(0xe2)
#define HDMI_PHY_PRE_EMPHASIS	HDMI(0xe3)
#define HDMI_PHY_FEEDBACK_DIV	HDMI(0xe7)
#define HDMI_PHY_PRE_DIV	HDMI(0xed)

struct rk616 {
	struct drm_bridge bridge;
	struct device *dev;
	struct regmap *map;
	struct clk *mclk;
	struct mutex edid_lock;
};

static const struct {
	unsigned int khz;
	u16 con0, con1;		/* output clock = input clock */
} rk616_plls[] = {
	{ 148500, 0x5276, 0x00bf },
	{  74250, 0x2014, 0x0142 },
	{  27000, 0x3015, 0x01c1 },
};

static struct rk616 *to_rk616(struct drm_bridge *bridge)
{
	return container_of(bridge, struct rk616, bridge);
}

static void rk616_power(struct rk616 *p, bool on)
{
	regmap_update_bits(p->map, HDMI_SYS_CTRL, SYS_PWR_OFF, on ? 0 : SYS_PWR_OFF);
}

static void rk616_standby(struct rk616 *p)
{
	regmap_write(p->map, HDMI_AV_MUTE, 0x03);
	rk616_power(p, false);
	regmap_write(p->map, HDMI_PHY_DRIVER, 0x00);
	regmap_write(p->map, HDMI_PHY_PRE_EMPHASIS, 0x00);
	regmap_write(p->map, HDMI_PHY_CHG_PWR, 0x00);
	regmap_write(p->map, HDMI_PHY_SYS_CTL, 0x2f);
}

static int rk616_init_hw(struct rk616 *p)
{
	unsigned int ddc = clk_get_rate(p->mclk) / 4 / 100000;
	u32 val;
	int ret;

	ret = regmap_read(p->map, CFGMISC, &val);
	if (ret)
		return dev_err_probe(p->dev, ret, "no answer from the RK616\n");
	dev_info(p->dev, "RK616 found, CFGMISC %#x, mclk %lu Hz\n", val, clk_get_rate(p->mclk));

	/* Both PLLs from the LCD0 pixel clock, no dividers */
	regmap_write(p->map, CLKSEL0, HIWORD(GENMASK(9, 0), 0));
	/* Codec clock from the clock input, scaler clock from PLL1 */
	regmap_write(p->map, CLKSEL1, HIWORD(BIT(3) | GENMASK(1, 0), BIT(3) | 2));
	regmap_write(p->map, CODEC_DIV, 0);
	regmap_write(p->map, PLL0_CON0, HIWORD(PLL_BYPASS, PLL_BYPASS));
	regmap_write(p->map, PLL0_CON1, HIWORD(PLL_PWR_DN, PLL_PWR_DN));
	regmap_write(p->map, PLL1_CON0, HIWORD(PLL_BYPASS, PLL_BYPASS));

	regmap_update_bits(p->map, HDMI_SYS_CTRL, SYS_NOT_RST_DIGITAL, SYS_NOT_RST_DIGITAL);
	usleep_range(1000, 2000);
	regmap_update_bits(p->map, HDMI_SYS_CTRL, SYS_NOT_RST_ANALOG, SYS_NOT_RST_ANALOG);
	usleep_range(1000, 2000);
	regmap_update_bits(p->map, HDMI_SYS_CTRL,
			   SYS_REG_CLK_INV | SYS_REG_CLK_SYS | SYS_PWR_OFF | SYS_INT_POL_HIGH,
			   SYS_REG_CLK_INV | SYS_REG_CLK_SYS | SYS_INT_POL_HIGH);
	rk616_standby(p);

	regmap_write(p->map, HDMI_DDC_FREQ_L, ddc & 0xff);
	return regmap_write(p->map, HDMI_DDC_FREQ_H, ddc >> 8);
}

static void rk616_vif_off(struct rk616 *p)
{
	regmap_write(p->map, VIF0_REG0, HIWORD(VIF_EN, 0));
	msleep(21);	/* let the current frame finish */
	regmap_write(p->map, CLKSEL2, HIWORD(VIF0_CLK_GATE, VIF0_CLK_GATE));
}

static void rk616_pll0_set(struct rk616 *p, unsigned int khz)
{
	unsigned int i, val;

	for (i = 0; i < ARRAY_SIZE(rk616_plls) - 1; i++)
		if (rk616_plls[i].khz == khz)
			break;

	regmap_write(p->map, PLL0_CON1, HIWORD(PLL_PWR_DN, PLL_PWR_DN));
	regmap_update_bits(p->map, PLL0_CON2, GENMASK(23, 0), 0x800000);
	regmap_write(p->map, PLL0_CON0, HIWORD(GENMASK(15, 0), rk616_plls[i].con0));
	regmap_write(p->map, PLL0_CON1, HIWORD(PLL_INT_MODE | GENMASK(8, 0),
					       PLL_INT_MODE | rk616_plls[i].con1));
	regmap_write(p->map, PLL0_CON1, HIWORD(PLL_PWR_DN, 0));
	if (regmap_read_poll_timeout(p->map, PLL0_CON1, val, val & PLL_LOCK, 1000, 30000))
		dev_err(p->dev, "PLL0 did not lock, is the pixel clock running?\n");
	usleep_range(5000, 6000);
}

static void rk616_route(struct rk616 *p, const struct drm_display_mode *m, bool pos)
{
	u32 hs = m->hsync_end - m->hsync_start, hst = m->htotal - m->hsync_start;
	u32 vs = m->vsync_end - m->vsync_start, vst = m->vtotal - m->vsync_start;

	regmap_update_bits(p->map, CFGMISC, HDMI_POL_MASK | HDMI_CLK_MASK,
			   (pos ? HDMI_POL_MASK : 0) | HDMI_CLK_VIF0);
	regmap_write(p->map, CLKSEL2,
		     HIWORD(HDMI_IN_MASK | VIF1_CLK_BYPASS | VIF0_CLK_BYPASS | VIF0_CLKIN_PLL1,
			    HDMI_IN_VIF0 | VIF1_CLK_BYPASS));
	regmap_write(p->map, SCL_REG0, HIWORD(BIT(0), 0));

	rk616_vif_off(p);
	rk616_pll0_set(p, m->clock);
	regmap_write(p->map, VIF0_REG1, BIT(16) | (pos ? 0xc1 : 0x01));
	regmap_write(p->map, VIF0_REG2, hs << 16 | m->htotal);
	regmap_write(p->map, VIF0_REG3, (hst + m->hdisplay) << 16 | hst);
	regmap_write(p->map, VIF0_REG4, vs << 16 | m->vtotal);
	regmap_write(p->map, VIF0_REG5, (vst + m->vdisplay) << 16 | vst);
	regmap_write(p->map, IO_CON0, HIWORD(VIF0_SYNC_EN, VIF0_SYNC_EN));
	regmap_write(p->map, CLKSEL2, HIWORD(VIF0_CLK_BYPASS | VIF0_CLK_GATE, 0));
	regmap_write(p->map, VIF0_REG0, HIWORD(VIF_DDR_BITS | VIF_EN, VIF_EN));
}

static void rk616_phy_on(struct rk616 *p)
{
	rk616_power(p, false);
	regmap_write(p->map, HDMI_PHY_DRIVER, 0x99);
	regmap_write(p->map, HDMI_PHY_PRE_EMPHASIS, 0x0f);
	regmap_write(p->map, HDMI_PHY_SYS_CTL, 0x2d);
	regmap_write(p->map, HDMI_PHY_SYS_CTL, 0x2c);
	regmap_write(p->map, HDMI_PHY_SYS_CTL, 0x28);
	regmap_write(p->map, HDMI_PHY_SYS_CTL, 0x20);
	regmap_write(p->map, HDMI_PHY_CHG_PWR, 0x0f);
	regmap_write(p->map, HDMI_PHY_SYNC, 0x00);
	regmap_write(p->map, HDMI_PHY_SYNC, 0x01);
	regmap_write(p->map, HDMI_AV_MUTE, 0x03);
	rk616_power(p, true);
}

static void rk616_avi(struct rk616 *p, struct drm_connector *connector,
		      const struct drm_display_mode *m)
{
	struct hdmi_avi_infoframe frame;
	u8 buf[HDMI_INFOFRAME_SIZE(AVI)];
	ssize_t len;
	int i;

	if (drm_hdmi_avi_infoframe_from_display_mode(&frame, connector, m))
		return;
	drm_hdmi_avi_infoframe_quant_range(&frame, connector, m, HDMI_QUANTIZATION_RANGE_FULL);
	len = hdmi_avi_infoframe_pack(&frame, buf, sizeof(buf));
	if (len < 0)
		return;
	regmap_write(p->map, HDMI_PACKET_INDEX, 0x06);
	for (i = 0; i < len; i++)
		regmap_write(p->map, HDMI_PACKET + i * 4, buf[i]);
}

/* The chip wants active low syncs on its input and makes its own for HDMI */
static int rk616_atomic_check(struct drm_bridge *bridge, struct drm_bridge_state *bridge_state,
			      struct drm_crtc_state *crtc_state,
			      struct drm_connector_state *conn_state)
{
	struct drm_display_mode *m = &crtc_state->adjusted_mode;

	m->flags &= ~(DRM_MODE_FLAG_PHSYNC | DRM_MODE_FLAG_PVSYNC);
	m->flags |= DRM_MODE_FLAG_NHSYNC | DRM_MODE_FLAG_NVSYNC;
	return 0;
}

static void rk616_atomic_enable(struct drm_bridge *bridge, struct drm_atomic_state *state)
{
	struct rk616 *p = to_rk616(bridge);
	struct drm_connector *connector;
	struct drm_connector_state *conn_state;
	struct drm_crtc_state *crtc_state;
	const struct drm_display_mode *m;
	bool hdmi;

	connector = drm_atomic_get_new_connector_for_encoder(state, bridge->encoder);
	if (WARN_ON(!connector))
		return;
	conn_state = drm_atomic_get_new_connector_state(state, connector);
	crtc_state = drm_atomic_get_new_crtc_state(state, conn_state->crtc);
	m = &crtc_state->adjusted_mode;
	hdmi = connector->display_info.is_hdmi;

	mutex_lock(&p->edid_lock);
	rk616_route(p, m, crtc_state->mode.flags & DRM_MODE_FLAG_PHSYNC);
	rk616_phy_on(p);
	regmap_write(p->map, HDMI_VIDEO1, 0x01);	/* RGB 4:4:4, external DE */
	regmap_write(p->map, HDMI_VIDEO2, 0x20);	/* 8 bits in, RGB out */
	regmap_write(p->map, HDMI_HDCP_CTRL, hdmi ? BIT(1) : 0);
	regmap_write(p->map, HDMI_VIDEO3, BIT(3));	/* no colour conversion */
	regmap_write(p->map, HDMI_TIMING_CTL, 0);
	if (hdmi)
		rk616_avi(p, connector, &crtc_state->mode);	/* unchanged sync flags, needed to find the VIC */
	regmap_write(p->map, HDMI_PHY_PRE_DIV, 0x0f);
	regmap_write(p->map, HDMI_PHY_FEEDBACK_DIV, 0x96);

	regmap_write(p->map, HDMI_AV_MUTE, 0x02);	/* picture on, sound off */
	rk616_power(p, true);
	rk616_power(p, false);
	rk616_power(p, true);
	regmap_write(p->map, HDMI_PHY_SYNC, 0x00);
	usleep_range(1000, 2000);
	regmap_write(p->map, HDMI_PHY_SYNC, 0x01);
	mutex_unlock(&p->edid_lock);
	dev_info(p->dev, "output %s %s\n", m->name, hdmi ? "HDMI" : "DVI");
}

static void rk616_atomic_disable(struct drm_bridge *bridge, struct drm_atomic_state *state)
{
	struct rk616 *p = to_rk616(bridge);

	mutex_lock(&p->edid_lock);
	rk616_standby(p);
	rk616_vif_off(p);
	mutex_unlock(&p->edid_lock);
}

static enum drm_mode_status rk616_mode_valid(struct drm_bridge *bridge,
					     const struct drm_display_info *info,
					     const struct drm_display_mode *m)
{
	u32 sync = m->flags & (DRM_MODE_FLAG_PHSYNC | DRM_MODE_FLAG_PVSYNC);
	int i;

	if (m->flags & (DRM_MODE_FLAG_INTERLACE | DRM_MODE_FLAG_DBLCLK))
		return MODE_NO_INTERLACE;
	/* Only equal sync polarities have known settings */
	if (sync == DRM_MODE_FLAG_PHSYNC || sync == DRM_MODE_FLAG_PVSYNC)
		return MODE_BAD;
	for (i = 0; i < ARRAY_SIZE(rk616_plls); i++)
		if (rk616_plls[i].khz == m->clock)
			return MODE_OK;
	return MODE_NOCLOCK;
}

static enum drm_connector_status rk616_detect(struct drm_bridge *bridge,
					      struct drm_connector *connector)
{
	struct rk616 *p = to_rk616(bridge);
	u32 val;

	if (regmap_read(p->map, HDMI_STATUS, &val))
		return connector_status_unknown;
	return val & STATUS_HOTPLUG ? connector_status_connected : connector_status_disconnected;
}

static int rk616_edid_block(void *data, u8 *buf, unsigned int block, size_t len)
{
	struct rk616 *p = data;
	unsigned int i, val;
	int ret;

	mutex_lock(&p->edid_lock);
	regmap_write(p->map, HDMI_INT_MASK1, INT_HOTPLUG | INT_EDID_READY);
	regmap_write(p->map, HDMI_INT_STATUS1, INT_EDID_READY);
	regmap_write(p->map, HDMI_EDID_FIFO_OFF, 0);
	regmap_write(p->map, HDMI_EDID_WORD, block % 2 ? 0x80 : 0);
	regmap_write(p->map, HDMI_EDID_SEGMENT, block / 2);
	ret = regmap_read_poll_timeout(p->map, HDMI_INT_STATUS1, val,
				       val & INT_EDID_READY, 5000, 200000);
	for (i = 0; !ret && i < len; i++) {
		ret = regmap_read(p->map, HDMI_EDID_FIFO, &val);
		buf[i] = val;
	}
	regmap_write(p->map, HDMI_INT_STATUS1, INT_EDID_READY);
	regmap_write(p->map, HDMI_INT_MASK1, INT_HOTPLUG);
	mutex_unlock(&p->edid_lock);
	return ret;
}

static const struct drm_edid *rk616_edid_read(struct drm_bridge *bridge,
					      struct drm_connector *connector)
{
	return drm_edid_read_custom(connector, rk616_edid_block, to_rk616(bridge));
}

static int rk616_attach(struct drm_bridge *bridge, struct drm_encoder *encoder,
			enum drm_bridge_attach_flags flags)
{
	return flags & DRM_BRIDGE_ATTACH_NO_CONNECTOR ? 0 : -EINVAL;
}

static const struct drm_bridge_funcs rk616_bridge_funcs = {
	.attach = rk616_attach,
	.atomic_duplicate_state = drm_atomic_helper_bridge_duplicate_state,
	.atomic_destroy_state = drm_atomic_helper_bridge_destroy_state,
	.atomic_reset = drm_atomic_helper_bridge_reset,
	.atomic_check = rk616_atomic_check,
	.atomic_enable = rk616_atomic_enable,
	.atomic_disable = rk616_atomic_disable,
	.mode_valid = rk616_mode_valid,
	.detect = rk616_detect,
	.edid_read = rk616_edid_read,
};

static const struct regmap_config rk616_regmap = {
	.reg_bits = 16,
	.val_bits = 32,
	.reg_stride = 4,
	.max_register = HDMI(0xff),
	.reg_format_endian = REGMAP_ENDIAN_LITTLE,
	.val_format_endian = REGMAP_ENDIAN_LITTLE,
};

static int rk616_probe(struct i2c_client *client)
{
	struct device *dev = &client->dev;
	struct gpio_desc *reset;
	struct rk616 *p;
	int ret;

	p = devm_drm_bridge_alloc(dev, struct rk616, bridge, &rk616_bridge_funcs);
	if (IS_ERR(p))
		return PTR_ERR(p);
	p->dev = dev;
	mutex_init(&p->edid_lock);

	p->mclk = devm_clk_get_enabled(dev, "mclk");
	if (IS_ERR(p->mclk))
		return dev_err_probe(dev, PTR_ERR(p->mclk), "no mclk\n");
	reset = devm_gpiod_get(dev, "reset", GPIOD_OUT_HIGH);
	if (IS_ERR(reset))
		return dev_err_probe(dev, PTR_ERR(reset), "no reset line\n");
	msleep(100);
	gpiod_set_value_cansleep(reset, 0);
	msleep(100);

	p->map = devm_regmap_init_i2c(client, &rk616_regmap);
	if (IS_ERR(p->map))
		return PTR_ERR(p->map);
	ret = rk616_init_hw(p);
	if (ret)
		return ret;

	p->bridge.of_node = dev->of_node;
	p->bridge.type = DRM_MODE_CONNECTOR_HDMIA;
	p->bridge.ops = DRM_BRIDGE_OP_DETECT | DRM_BRIDGE_OP_EDID;
	return devm_drm_bridge_add(dev, &p->bridge);
}

static const struct of_device_id rk616_of_match[] = { { .compatible = "rockchip,rk616" }, { } };
MODULE_DEVICE_TABLE(of, rk616_of_match);

static struct i2c_driver rk616_driver = {
	.probe = rk616_probe,
	.driver = { .name = "rk616", .of_match_table = rk616_of_match },
};
module_i2c_driver(rk616_driver);

MODULE_DESCRIPTION("Rockchip RK616 HDMI output");
MODULE_LICENSE("GPL");
