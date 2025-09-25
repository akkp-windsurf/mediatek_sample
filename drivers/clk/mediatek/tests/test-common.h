/* SPDX-License-Identifier: GPL-2.0-only */
/*
 * Common test utilities for MediaTek clock and power management tests
 */

#ifndef __MTK_CLK_TEST_COMMON_H
#define __MTK_CLK_TEST_COMMON_H

#include <kunit/test.h>
#include <linux/regmap.h>
#include <linux/platform_device.h>
#include <linux/pm_domain.h>
#include <linux/clk-provider.h>

struct mock_regmap_data {
	u32 reg;
	u32 val;
};

struct mock_regmap {
	struct regmap regmap;
	struct mock_regmap_data *data;
	size_t data_count;
	int read_ret;
	int write_ret;
};

struct mock_platform_device {
	struct platform_device pdev;
	struct device_node *of_node;
	int irq_hwv;
	int irq_hfrp_hwv;
};

struct mock_genpd {
	struct generic_pm_domain genpd;
	struct list_head dev_list;
	bool power_on;
	int usage_count;
};

struct mock_regmap *mock_regmap_create(struct kunit *test, 
				       struct mock_regmap_data *data,
				       size_t data_count);
void mock_regmap_set_read_result(struct mock_regmap *mock, int ret);
void mock_regmap_set_write_result(struct mock_regmap *mock, int ret);
u32 mock_regmap_get_reg_value(struct mock_regmap *mock, u32 reg);
void mock_regmap_set_reg_value(struct mock_regmap *mock, u32 reg, u32 val);

struct mock_platform_device *mock_platform_device_create(struct kunit *test);
void mock_platform_device_set_irq(struct mock_platform_device *mock, 
				   const char *name, int irq);

struct mock_genpd *mock_genpd_create(struct kunit *test, const char *name);
void mock_genpd_set_power_state(struct mock_genpd *mock, bool on);
void mock_genpd_add_device(struct mock_genpd *mock, struct device *dev);

#define MOCK_PD_COUNT 106

extern const char *mock_pd_names[MOCK_PD_COUNT];
extern int mock_off_mtcmos_ids[MOCK_PD_COUNT + 1];

#endif /* __MTK_CLK_TEST_COMMON_H */
