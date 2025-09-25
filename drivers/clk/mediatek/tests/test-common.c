/*
 * Common test utilities for MediaTek clock and power management tests
 */

#include <kunit/test.h>
#include <linux/regmap.h>
#include <linux/platform_device.h>
#include <linux/pm_domain.h>
#include <linux/of.h>
#include <linux/interrupt.h>
#include "test-common.h"
#include "../clk-gate.h"
#include "../mtk-pd-chk.h"

static int mock_regmap_read(void *context, unsigned int reg, unsigned int *val)
{
	struct mock_regmap *mock = context;
	size_t i;

	if (mock->read_ret != 0)
		return mock->read_ret;

	for (i = 0; i < mock->data_count; i++) {
		if (mock->data[i].reg == reg) {
			*val = mock->data[i].val;
			return 0;
		}
	}

	*val = 0;
	return 0;
}

static int mock_regmap_write(void *context, unsigned int reg, unsigned int val)
{
	struct mock_regmap *mock = context;
	size_t i;

	if (mock->write_ret != 0)
		return mock->write_ret;

	for (i = 0; i < mock->data_count; i++) {
		if (mock->data[i].reg == reg) {
			mock->data[i].val = val;
			return 0;
		}
	}

	return 0;
}

static const struct regmap_config mock_regmap_config = {
	.reg_bits = 32,
	.val_bits = 32,
	.reg_stride = 4,
};

static const struct regmap_bus mock_regmap_bus = {
	.reg_read = mock_regmap_read,
	.reg_write = mock_regmap_write,
};

struct mock_regmap *mock_regmap_create(struct kunit *test,
				       struct mock_regmap_data *data,
				       size_t data_count)
{
	struct mock_regmap *mock;
	struct regmap *regmap;

	mock = kunit_kzalloc(test, sizeof(*mock), GFP_KERNEL);
	if (!mock)
		return NULL;

	mock->data = data;
	mock->data_count = data_count;
	mock->read_ret = 0;
	mock->write_ret = 0;

	regmap = regmap_init(NULL, &mock_regmap_bus, mock, &mock_regmap_config);
	if (IS_ERR(regmap))
		return NULL;

	memcpy(&mock->regmap, regmap, sizeof(*regmap));
	return mock;
}

void mock_regmap_set_read_result(struct mock_regmap *mock, int ret)
{
	mock->read_ret = ret;
}

void mock_regmap_set_write_result(struct mock_regmap *mock, int ret)
{
	mock->write_ret = ret;
}

u32 mock_regmap_get_reg_value(struct mock_regmap *mock, u32 reg)
{
	size_t i;

	for (i = 0; i < mock->data_count; i++) {
		if (mock->data[i].reg == reg)
			return mock->data[i].val;
	}
	return 0;
}

void mock_regmap_set_reg_value(struct mock_regmap *mock, u32 reg, u32 val)
{
	size_t i;

	for (i = 0; i < mock->data_count; i++) {
		if (mock->data[i].reg == reg) {
			mock->data[i].val = val;
			return;
		}
	}
}

static int mock_platform_get_irq_byname(struct platform_device *pdev, const char *name)
{
	struct mock_platform_device *mock = container_of(pdev, struct mock_platform_device, pdev);

	if (strcmp(name, "hwv_irq") == 0)
		return mock->irq_hwv;
	if (strcmp(name, "hfrp_hwv_irq") == 0)
		return mock->irq_hfrp_hwv;

	return -ENOENT;
}

struct mock_platform_device *mock_platform_device_create(struct kunit *test)
{
	struct mock_platform_device *mock;

	mock = kunit_kzalloc(test, sizeof(*mock), GFP_KERNEL);
	if (!mock)
		return NULL;

	mock->pdev.dev.of_node = kunit_kzalloc(test, sizeof(struct device_node), GFP_KERNEL);
	mock->irq_hwv = -1;
	mock->irq_hfrp_hwv = -1;

	return mock;
}

void mock_platform_device_set_irq(struct mock_platform_device *mock,
				   const char *name, int irq)
{
	if (strcmp(name, "hwv_irq") == 0)
		mock->irq_hwv = irq;
	else if (strcmp(name, "hfrp_hwv_irq") == 0)
		mock->irq_hfrp_hwv = irq;
}

struct mock_genpd *mock_genpd_create(struct kunit *test, const char *name)
{
	struct mock_genpd *mock;

	mock = kunit_kzalloc(test, sizeof(*mock), GFP_KERNEL);
	if (!mock)
		return NULL;

	mock->genpd.name = kunit_kstrdup(test, name, GFP_KERNEL);
	INIT_LIST_HEAD(&mock->dev_list);
	mock->power_on = false;
	mock->usage_count = 0;

	return mock;
}

void mock_genpd_set_power_state(struct mock_genpd *mock, bool on)
{
	mock->power_on = on;
}

void mock_genpd_add_device(struct mock_genpd *mock, struct device *dev)
{
	struct pm_domain_data *pdd;

	pdd = kzalloc(sizeof(*pdd), GFP_KERNEL);
	if (!pdd)
		return;

	pdd->dev = dev;
	list_add(&pdd->list_node, &mock->dev_list);
}

const char *mock_pd_names[MOCK_PD_COUNT] = {
	"pd-conn", "pd-apifr-io", "pd-apifr-io-est", "pd-apifr-mem",
	"pd-apifr-hash", "pd-peri", "pd-ssusb-dp-phy-p0", "pd-ssusb-p0",
	"pd-ufs0", "pd-ufs1", "pd-ufs0-phy", "pd-ufs1-phy",
	"pd-pextp-mac0", "pd-pextp-mac1", "pd-pextp-phy0", "pd-pextp-phy1",
	"pd-audio", "pd-adsp-top", "pd-adsp-infra", "pd-adsp-ao",
	"pd-mm-proc", "pd-dpm0", "pd-dpm1", "pd-dpm2", "pd-dpm3",
	"pd-emi0", "pd-emi1", "pd-emi-infra", "pd-emi-infra-rv33",
	"pd-ssrsys", "pd-spu-ise", "pd-spu-hwrot", "pd-zram",
	"pd-ch-infra-bus-a", "pd-ch-infra-off-a", "pd-img-dip",
	"pd-img-dip-cine", "pd-img-traw", "pd-img-main", "pd-img-vcore",
	"pd-img-wpe-eis", "pd-img-wpe-tnr", "pd-img-wpe-lite",
	"pd-vde0", "pd-vde1", "pd-vde-vcore0", "pd-ven0", "pd-ven1",
	"pd-ven2", "pd-ven3", "pd-ven-mdp", "pd-cam-mraw", "pd-cam-rawa",
	"pd-cam-rawb", "pd-cam-rawc", "pd-cam-rmsa", "pd-cam-rmsb",
	"pd-cam-rmsc", "pd-cam-main", "pd-cam-vcore", "pd-cam-ccu",
	"pd-disp-vcore", "pd-dis0-a", "pd-dis0-b", "pd-dis1-a",
	"pd-dis1-b", "pd-ovl0", "pd-ovl1", "pd-ovl2", "pd-disp-dptx",
	"pd-vdisp-peri", "pd-mml0", "pd-mml1", "pd-mml2", "pd-mm-infra0",
	"pd-mm-infra1", "pd-mm-infra2", "pd-mm-infra-ao", "pd-csi-bs-rx",
	"pd-dsi-phy0", "pd-dsi-phy1", "pd-dsi-phy2",
	"pd-test-74", "pd-test-75", "pd-test-76", "pd-test-77", "pd-test-78",
	"pd-test-79", "pd-test-80", "pd-test-81", "pd-test-82", "pd-test-83",
	"pd-test-84", "pd-test-85", "pd-test-86", "pd-test-87", "pd-test-88",
	"pd-test-89", "pd-test-90", "pd-test-91", "pd-test-92", "pd-test-93",
	"pd-test-94", "pd-test-95", "pd-test-96", "pd-test-97", "pd-test-98",
	"pd-test-99", "pd-test-100", "pd-test-101", "pd-test-102", "pd-test-103",
	"pd-test-104", "pd-test-105"
};

int mock_off_mtcmos_ids[MOCK_PD_COUNT + 1] = {
	0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19,
	20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31, 32, 33, 34, 35, 36, 37,
	38, 39, 40, 41, 42, 43, 44, 45, 46, 47, 48, 49, 50, 51, 52, 53, 54, 55,
	56, 57, 58, 59, 60, 61, 62, 63, 64, 65, 66, 67, 68, 69, 70, 71, 72, 73,
	74, 75, 76, 77, 78, 79, 80, 81, 82, 83, 84, 85, 86, 87, 88, 89, 90, 91,
	92, 93, 94, 95, 96, 97, 98, 99, 100, 101, 102, 103, 104, 105, -1
};
