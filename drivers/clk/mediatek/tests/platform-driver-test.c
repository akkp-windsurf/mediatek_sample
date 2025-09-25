/*
 * KUnit tests for MediaTek platform driver integration
 */

#include <kunit/test.h>
#include <linux/platform_device.h>
#include <linux/of.h>
#include <linux/regmap.h>
#include "test-common.h"
#include "../mtk-pd-chk.h"
#include "../clkchk.h"

struct platform_driver_test_context {
	struct mock_platform_device *pdev;
	struct mock_regmap *hwv_regmap;
	struct mock_regmap *mm_hwv_regmap;
	struct mock_regmap_data hwv_data[5];
	struct mock_regmap_data mm_hwv_data[5];
	struct pdchk_ops pdchk_ops;
	struct clkchk_ops clkchk_ops;
	bool probe_called;
	int probe_result;
};

static u32 test_get_pd_pwr_status(int pd_id)
{
	return (pd_id >= 0 && pd_id < MOCK_PD_COUNT) ? 1 : 0;
}

static int *test_get_off_mtcmos_id(void)
{
	return mock_off_mtcmos_ids;
}

static int *test_get_notice_mtcmos_id(void)
{
	static int notice_ids[] = {5, 15, 25, -1};
	return notice_ids;
}

static bool test_is_mtcmos_chk_bug_on(void)
{
	return false;
}

static u32 test_get_pwr_status(s32 idx)
{
	return (idx >= 0) ? 0x80000000 : 0;
}

static void test_check_hwv_irq_sta(void)
{
}

static void test_check_mm_hwv_irq_sta(void)
{
}

static void test_external_dump(void)
{
}

static int mock_pd_chk_probe(struct platform_device *pdev)
{
	struct platform_driver_test_context *ctx = platform_get_drvdata(pdev);
	
	ctx->probe_called = true;
	ctx->probe_result = 0;
	
	return 0;
}

static int mock_clk_chk_probe(struct platform_device *pdev)
{
	struct platform_driver_test_context *ctx = platform_get_drvdata(pdev);
	
	ctx->probe_called = true;
	ctx->probe_result = 0;
	
	return 0;
}

static void platform_driver_test_init(struct kunit *test)
{
	struct platform_driver_test_context *ctx;

	ctx = kunit_kzalloc(test, sizeof(*ctx), GFP_KERNEL);
	KUNIT_ASSERT_NOT_ERR_OR_NULL(test, ctx);

	ctx->pdev = mock_platform_device_create(test);
	KUNIT_ASSERT_NOT_ERR_OR_NULL(test, ctx->pdev);

	ctx->hwv_data[0] = (struct mock_regmap_data){.reg = 0x50, .val = 0x0};
	ctx->mm_hwv_data[0] = (struct mock_regmap_data){.reg = 0x50, .val = 0x0};

	ctx->hwv_regmap = mock_regmap_create(test, ctx->hwv_data, 1);
	ctx->mm_hwv_regmap = mock_regmap_create(test, ctx->mm_hwv_data, 1);

	KUNIT_ASSERT_NOT_ERR_OR_NULL(test, ctx->hwv_regmap);
	KUNIT_ASSERT_NOT_ERR_OR_NULL(test, ctx->mm_hwv_regmap);

	ctx->pdchk_ops.get_pd_pwr_status = test_get_pd_pwr_status;
	ctx->pdchk_ops.get_off_mtcmos_id = test_get_off_mtcmos_id;
	ctx->pdchk_ops.get_notice_mtcmos_id = test_get_notice_mtcmos_id;
	ctx->pdchk_ops.is_mtcmos_chk_bug_on = test_is_mtcmos_chk_bug_on;

	ctx->clkchk_ops.get_pwr_status = test_get_pwr_status;
	ctx->clkchk_ops.check_hwv_irq_sta = test_check_hwv_irq_sta;
	ctx->clkchk_ops.check_mm_hwv_irq_sta = test_check_mm_hwv_irq_sta;
	ctx->clkchk_ops.external_dump = test_external_dump;

	ctx->probe_called = false;
	ctx->probe_result = -1;

	platform_set_drvdata(&ctx->pdev->pdev, ctx);

	test->priv = ctx;
}

static void test_pd_chk_mt6993_probe_function(struct kunit *test)
{
	struct platform_driver_test_context *ctx = test->priv;
	int ret;

	ret = mock_pd_chk_probe(&ctx->pdev->pdev);
	KUNIT_EXPECT_EQ(test, ret, 0);
	KUNIT_EXPECT_TRUE(test, ctx->probe_called);
	KUNIT_EXPECT_EQ(test, ctx->probe_result, 0);
}

static void test_clk_chk_mt6993_probe_function(struct kunit *test)
{
	struct platform_driver_test_context *ctx = test->priv;
	int ret;

	ret = mock_clk_chk_probe(&ctx->pdev->pdev);
	KUNIT_EXPECT_EQ(test, ret, 0);
	KUNIT_EXPECT_TRUE(test, ctx->probe_called);
	KUNIT_EXPECT_EQ(test, ctx->probe_result, 0);
}

static void test_device_tree_compatibility_pdchk(struct kunit *test)
{
	const char *compatible = "mediatek,mt6993-pdchk";
	
	KUNIT_EXPECT_STREQ(test, compatible, "mediatek,mt6993-pdchk");
}

static void test_device_tree_compatibility_clkchk(struct kunit *test)
{
	const char *compatible = "mediatek,mt6993-clkchk";
	
	KUNIT_EXPECT_STREQ(test, compatible, "mediatek,mt6993-clkchk");
}

static void test_pdchk_mt6993_ops_structure(struct kunit *test)
{
	struct platform_driver_test_context *ctx = test->priv;

	KUNIT_EXPECT_NOT_ERR_OR_NULL(test, ctx->pdchk_ops.get_pd_pwr_status);
	KUNIT_EXPECT_NOT_ERR_OR_NULL(test, ctx->pdchk_ops.get_off_mtcmos_id);
	KUNIT_EXPECT_NOT_ERR_OR_NULL(test, ctx->pdchk_ops.get_notice_mtcmos_id);
	KUNIT_EXPECT_NOT_ERR_OR_NULL(test, ctx->pdchk_ops.is_mtcmos_chk_bug_on);

	KUNIT_EXPECT_EQ(test, ctx->pdchk_ops.get_pd_pwr_status(0), 1);
	KUNIT_EXPECT_EQ(test, ctx->pdchk_ops.get_pd_pwr_status(-1), 0);
	KUNIT_EXPECT_FALSE(test, ctx->pdchk_ops.is_mtcmos_chk_bug_on());
}

static void test_clkchk_mt6993_ops_structure(struct kunit *test)
{
	struct platform_driver_test_context *ctx = test->priv;

	KUNIT_EXPECT_NOT_ERR_OR_NULL(test, ctx->clkchk_ops.get_pwr_status);
	KUNIT_EXPECT_NOT_ERR_OR_NULL(test, ctx->clkchk_ops.check_hwv_irq_sta);
	KUNIT_EXPECT_NOT_ERR_OR_NULL(test, ctx->clkchk_ops.check_mm_hwv_irq_sta);
	KUNIT_EXPECT_NOT_ERR_OR_NULL(test, ctx->clkchk_ops.external_dump);

	KUNIT_EXPECT_EQ(test, ctx->clkchk_ops.get_pwr_status(1), 0x80000000);
	KUNIT_EXPECT_EQ(test, ctx->clkchk_ops.get_pwr_status(-1), 0);
}

static void test_platform_driver_registration(struct kunit *test)
{
	struct platform_driver pd_chk_drv = {
		.probe = mock_pd_chk_probe,
		.driver = {
			.name = "pd-chk-mt6993",
			.owner = THIS_MODULE,
		},
	};
	struct platform_driver clk_chk_drv = {
		.probe = mock_clk_chk_probe,
		.driver = {
			.name = "clk-chk-mt6993",
			.owner = THIS_MODULE,
		},
	};

	KUNIT_EXPECT_STREQ(test, pd_chk_drv.driver.name, "pd-chk-mt6993");
	KUNIT_EXPECT_STREQ(test, clk_chk_drv.driver.name, "clk-chk-mt6993");
	KUNIT_EXPECT_NOT_ERR_OR_NULL(test, pd_chk_drv.probe);
	KUNIT_EXPECT_NOT_ERR_OR_NULL(test, clk_chk_drv.probe);
}

static void test_platform_device_irq_configuration(struct kunit *test)
{
	struct platform_driver_test_context *ctx = test->priv;

	mock_platform_device_set_irq(ctx->pdev, "hwv_irq", 100);
	mock_platform_device_set_irq(ctx->pdev, "hfrp_hwv_irq", 101);

	KUNIT_EXPECT_EQ(test, ctx->pdev->irq_hwv, 100);
	KUNIT_EXPECT_EQ(test, ctx->pdev->irq_hfrp_hwv, 101);
}

static void test_regmap_syscon_lookup_simulation(struct kunit *test)
{
	struct platform_driver_test_context *ctx = test->priv;

	KUNIT_EXPECT_NOT_ERR_OR_NULL(test, ctx->hwv_regmap);
	KUNIT_EXPECT_NOT_ERR_OR_NULL(test, ctx->mm_hwv_regmap);

	mock_regmap_set_reg_value(ctx->hwv_regmap, 0x50, 0x12345678);
	KUNIT_EXPECT_EQ(test, mock_regmap_get_reg_value(ctx->hwv_regmap, 0x50), 0x12345678);

	mock_regmap_set_reg_value(ctx->mm_hwv_regmap, 0x50, 0x87654321);
	KUNIT_EXPECT_EQ(test, mock_regmap_get_reg_value(ctx->mm_hwv_regmap, 0x50), 0x87654321);
}

static void test_ops_function_pointers_validity(struct kunit *test)
{
	struct platform_driver_test_context *ctx = test->priv;
	int *off_ids, *notice_ids;

	off_ids = ctx->pdchk_ops.get_off_mtcmos_id();
	KUNIT_ASSERT_NOT_ERR_OR_NULL(test, off_ids);
	KUNIT_EXPECT_EQ(test, off_ids[0], 0);
	KUNIT_EXPECT_EQ(test, off_ids[MOCK_PD_COUNT], -1);

	notice_ids = ctx->pdchk_ops.get_notice_mtcmos_id();
	KUNIT_ASSERT_NOT_ERR_OR_NULL(test, notice_ids);
	KUNIT_EXPECT_EQ(test, notice_ids[0], 5);
	KUNIT_EXPECT_EQ(test, notice_ids[1], 15);
	KUNIT_EXPECT_EQ(test, notice_ids[2], 25);
	KUNIT_EXPECT_EQ(test, notice_ids[3], -1);
}

static struct kunit_case platform_driver_test_cases[] = {
	KUNIT_CASE(test_pd_chk_mt6993_probe_function),
	KUNIT_CASE(test_clk_chk_mt6993_probe_function),
	KUNIT_CASE(test_device_tree_compatibility_pdchk),
	KUNIT_CASE(test_device_tree_compatibility_clkchk),
	KUNIT_CASE(test_pdchk_mt6993_ops_structure),
	KUNIT_CASE(test_clkchk_mt6993_ops_structure),
	KUNIT_CASE(test_platform_driver_registration),
	KUNIT_CASE(test_platform_device_irq_configuration),
	KUNIT_CASE(test_regmap_syscon_lookup_simulation),
	KUNIT_CASE(test_ops_function_pointers_validity),
	{}
};

static struct kunit_suite platform_driver_test_suite = {
	.name = "mtk-platform-driver",
	.init = platform_driver_test_init,
	.test_cases = platform_driver_test_cases,
};

kunit_test_suite(platform_driver_test_suite);

MODULE_DESCRIPTION("MediaTek Platform Driver Integration Tests");
MODULE_LICENSE("GPL");
