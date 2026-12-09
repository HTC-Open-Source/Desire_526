#include <linux/platform_device.h>
#include <linux/of.h>
#include <linux/of_device.h>
#include <linux/of_gpio.h>
#include <linux/i2c.h>
#include <asm/mach-types.h>
#include <mach/msm_memtypes.h>
#include <mach/board.h>
#include <linux/debug_display.h>
#include <linux/htc_flags.h>
#include "../../../../drivers/video/msm/mdss/mdss_dsi.h"

#define PANEL_ID_A13_TIANMA_HIMAX 1
#define PANEL_ID_A13_TIANMA_A2_HIMAX 2
#define PANEL_ID_A13_BITLAND_ILI 3

#ifdef	CONFIG_HTC_PNPMGR
extern void set_screen_status(bool onoff);
#endif

struct dsi_power_data {
	uint32_t sysrev;         
	struct regulator *vddio; 
	struct regulator *vdda;  
	struct regulator *vddpll; 
	int lcm_3v; 
	int lcm_bl_en; 
};

#ifdef MODULE
extern struct module __this_module;
#define THIS_MODULE (&__this_module)
#else
#define THIS_MODULE ((struct module *)0)
#endif

static struct kobject *android_disp_kobj;
static uint8_t panel_id;
const char bootstr[] = "offmode_charging";

struct lcd_vendor_info {
	int idx;
	char vendor[64];
};

struct lcd_vendor_info lcd_name[] = {
	{0, "null panel"},
	{1, "Tianma HX8389B"},
	{2, "Tianma A2 HX8389B"},
	{3, "BitLand ILI9807"},
};

static ssize_t disp_vendor_show(struct device *dev, struct device_attribute *attr, char *buf)
{
	ssize_t ret = 0;

	ret = snprintf(buf, PAGE_SIZE, "%s\n", lcd_name[panel_id].vendor);

	return ret;
}
static DEVICE_ATTR(vendor, S_IRUGO, disp_vendor_show, NULL);

void htc_display_sysfs_init(bool status)
{
	if (status) {
		android_disp_kobj = kobject_create_and_add("android_display", NULL);
		if (!android_disp_kobj)
			PR_DISP_ERR("%s: subsystem register failed\n", __func__);

		if(sysfs_create_file(android_disp_kobj, &dev_attr_vendor.attr))
			PR_DISP_ERR("Fail to create sysfs file(vendor)\n");
	} else {
		sysfs_remove_file(android_disp_kobj, &dev_attr_vendor.attr);
		kobject_del(android_disp_kobj);
	}
}

static int htc_a13_regulator_init(struct platform_device *pdev)
{
	int ret = 0;
	struct mdss_dsi_ctrl_pdata *ctrl_pdata = NULL;
	struct dsi_power_data *pwrdata = NULL;

	if (!pdev) {
		pr_err("%s: invalid input\n", __func__);
		return -EINVAL;
	}

	ctrl_pdata = platform_get_drvdata(pdev);
	if (!ctrl_pdata) {
		pr_err("%s: invalid driver data\n", __func__);
		return -EINVAL;
	}

	pwrdata = devm_kzalloc(&pdev->dev,
				sizeof(struct dsi_power_data), GFP_KERNEL);
	if (!pwrdata) {
		pr_err("[DISP] %s: FAILED to alloc pwrdata\n", __func__);
		return -ENOMEM;
	}

	ctrl_pdata->dsi_pwrctrl_data = pwrdata;

	
	pwrdata->vddio = devm_regulator_get(&pdev->dev, "vddio");
	if (IS_ERR(pwrdata->vddio)) {
		pr_err("%s: could not get vddio reg, rc=%ld\n",
			__func__, PTR_ERR(pwrdata->vddio));
		return PTR_ERR(pwrdata->vddio);
	}

	ret = regulator_set_voltage(pwrdata->vddio, 1800000,
	        1800000);
	if (ret) {
		pr_err("%s: set voltage failed on vddio vreg, rc=%d\n",
			__func__, ret);
		return ret;
	}

#if 0 
	pwrdata->vdda = devm_regulator_get(&pdev->dev, "vdda");
	if (IS_ERR(pwrdata->vdda)) {
		pr_err("%s: could not get vdda vreg, rc=%ld\n",
			__func__, PTR_ERR(pwrdata->vdda));
		return PTR_ERR(pwrdata->vdda);
	}
	ret = regulator_set_voltage(pwrdata->vdda, 1200000,
		1200000);
	if (ret) {
	    pr_err("%s: set voltage failed on vdda vreg, rc=%d\n",
	        __func__, ret);
	    return ret;
	}
#endif
	
	pwrdata->lcm_3v = of_get_named_gpio(pdev->dev.of_node,
						"htc,lcm_3v-gpio", 0);
	
	pwrdata->lcm_bl_en = of_get_named_gpio(pdev->dev.of_node,
						"htc,lcm_bl_en-gpio", 0);

	
	panel_id = ctrl_pdata->panel_data.panel_info.panel_id;
	if(strcmp(htc_get_bootmode(), bootstr))
		htc_display_sysfs_init(1);

	return 0;
}

static int htc_a13_regulator_deinit(struct platform_device *pdev)
{

	if(strcmp(htc_get_bootmode(), bootstr))
		htc_display_sysfs_init(0);

	return 0;
}

void htc_a13_panel_reset(struct mdss_panel_data *pdata, int enable)
{
	struct mdss_dsi_ctrl_pdata *ctrl_pdata = NULL;
	if (pdata == NULL) {
		pr_err("%s: Invalid input data\n", __func__);
		return;
	}

	ctrl_pdata = container_of(pdata, struct mdss_dsi_ctrl_pdata,
				panel_data);

	if (!gpio_is_valid(ctrl_pdata->rst_gpio)) {
		pr_err("%s:%d, reset line not configured\n",
			   __func__, __LINE__);
		return;
	}

	pr_debug("%s: enable = %d\n", __func__, enable);
	if (enable) {
		if (pdata->panel_info.first_power_on == 1) {
			PR_DISP_INFO("reset already on in first time\n");
			return;
		}
		if (pdata->panel_info.panel_id == PANEL_ID_A13_TIANMA_HIMAX ||
			pdata->panel_info.panel_id == PANEL_ID_A13_TIANMA_A2_HIMAX) {
			gpio_set_value((ctrl_pdata->rst_gpio), 1);
			usleep(10000);
			gpio_set_value((ctrl_pdata->rst_gpio), 0);
			usleep(50000);
			gpio_set_value((ctrl_pdata->rst_gpio), 1);
			usleep(10000);
		} else if (pdata->panel_info.panel_id == PANEL_ID_A13_BITLAND_ILI) {
			gpio_set_value((ctrl_pdata->rst_gpio), 1);
			usleep(1000);
			gpio_set_value((ctrl_pdata->rst_gpio), 0);
			usleep(10000);
			gpio_set_value((ctrl_pdata->rst_gpio), 1);
			usleep(120000);
		}
	} else {
		gpio_set_value((ctrl_pdata->rst_gpio), 0);
		usleep(5000);
	}
}

static int htc_a13_panel_power_on(struct mdss_panel_data *pdata, int enable)
{
	int ret;

	struct mdss_dsi_ctrl_pdata *ctrl_pdata = NULL;
	struct dsi_power_data *pwrdata = NULL;

	PR_DISP_INFO("%s: en=%d\n", __func__, enable);
	if (pdata == NULL) {
		pr_err("%s: Invalid input data\n", __func__);
		return -EINVAL;
	}

	ctrl_pdata = container_of(pdata, struct mdss_dsi_ctrl_pdata,
				panel_data);
	pwrdata = ctrl_pdata->dsi_pwrctrl_data;

	if (!pwrdata) {
		pr_err("%s: pwrdata not initialized\n", __func__);
		return -EINVAL;
	}

	if (enable) {
#if 0
		ret = regulator_set_optimum_mode(pwrdata->vddio, 100000);
		if (ret < 0) {
			pr_err("%s: vddio set opt mode failed.\n",
				__func__);
			return ret;
		}
#endif
#if 0 
		ret = regulator_set_optimum_mode(pwrdata->vdda, 100000);
		if (ret < 0) {
			pr_err("%s: vdda set opt mode failed.\n",
				__func__);
			return ret;
		}
#endif
		
		ret = regulator_enable(pwrdata->vddio);
		if (ret) {
			pr_err("%s: Failed to enable regulator.\n",
				__func__);
			return ret;
		}
		usleep(1000);

#if 0 
		
		ret = regulator_enable(pwrdata->vdda);
		if (ret) {
			pr_err("%s: Failed to enable regulator : vdda.\n",
				__func__);
			return ret;
		}
		msleep(20);
#endif

		
		gpio_set_value(pwrdata->lcm_3v, 1);
		usleep(1000);

		gpio_set_value(pwrdata->lcm_bl_en, 1);
		usleep(1000);
	} else {
		gpio_set_value(pwrdata->lcm_bl_en, 0);

		
		gpio_set_value(pwrdata->lcm_3v, 0);
		usleep(1000);

#if 0 
		ret = regulator_disable(pwrdata->vdda);
		if (ret) {
			pr_err("%s: Failed to disable regulator.\n",
				__func__);
			return ret;
		}
#endif
		
		ret = regulator_disable(pwrdata->vddio);
		if (ret) {
			pr_err("%s: Failed to disable regulator : vddio.\n",
				__func__);
			return ret;
		}
		usleep(2000);
#if 0
		ret = regulator_set_optimum_mode(pwrdata->vddio, 100);
		if (ret < 0) {
			pr_err("%s: vdd_io_vreg set opt mode failed.\n",
				__func__);
			return ret;
		}
#endif
#if 0 
		ret = regulator_set_optimum_mode(pwrdata->vdda, 100);
		if (ret < 0) {
			pr_err("%s: vdda_vreg set opt mode failed.\n",
				__func__);
			return ret;
		}
#endif
	}
	PR_DISP_INFO("%s: en=%d done\n", __func__, enable);

#ifdef  CONFIG_HTC_PNPMGR
	
	if (enable)
		set_screen_status(true);
	else
		set_screen_status(false);
#endif

	return 0;
}

static struct mdss_dsi_pwrctrl dsi_pwrctrl = {
	.dsi_regulator_init = htc_a13_regulator_init,
	.dsi_regulator_deinit = htc_a13_regulator_deinit,
	.dsi_power_on = htc_a13_panel_power_on,
	.dsi_panel_reset = htc_a13_panel_reset,
};

static struct platform_device dsi_pwrctrl_device = {
	.name          = "mdss_dsi_pwrctrl",
	.id            = -1,
	.dev.platform_data = &dsi_pwrctrl,
};

int __init htc_8909_dsi_panel_power_register(void)
{
	pr_info("%s#%d\n", __func__, __LINE__);
	platform_device_register(&dsi_pwrctrl_device);
	return 0;
}

arch_initcall(htc_8909_dsi_panel_power_register);
