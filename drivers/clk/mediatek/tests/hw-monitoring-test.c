/*
 * KUnit tests for MediaTek hardware monitoring
 */

#include <kunit/test.h>
#include <linux/interrupt.h>
#include <linux/platform_device.h>
#include <linux/regmap.h>
#include "test-common.h"
#include "../mtk-pd-chk.h"
#include "../clkchk.h"

#define HWV_IRQ_STATUS 0x50
#define HWV_INT_TIMEOUT_TRIGGER 0x07FD07FD

struct hw_monitoring_test_context {
	struct mock_regmap *hwv_regmap;
	struct mock_regmap *mm_hwv_regmap;
	struct mock_regmap_data hwv_data[10];
	struct mock_regmap_data mm_hwv_data[10];
	struct mock_platform_device *pdev;
	int hwv_irq;
	int hfrp_hwv_irq;
	bool irq_handled;
	bool hwv_irq_triggered;
	bool mm_hwv_irq_triggered;
};

static irqreturn_t mock_hwv_irq_handler(int irq, void *dev_id)
{
	struct hw_monitoring_test_context *ctx = dev_id;
	
	ctx->irq_handled = true;
	
	if (irq == ctx->hwv_irq)
		ctx->hwv_irq_triggered = true;
	if (irq == ctx->hfrp_hwv_irq)
		ctx->mm_hwv_irq_triggered = true;
		
	return IRQ_HANDLED;
}

static void mock_check_hwv_irq_sta(struct hw_monitoring_test_context *ctx)
{
	u32 irq_sta;
	
	regmap_read(&ctx->hwv_regmap->regmap, HWV_IRQ_STATUS, &irq_sta);
	
	if ((irq_sta & HWV_INT_TIMEOUT_TRIGGER) != 0) {
		ctx->hwv_irq_triggered = true;
	}
}

static void mock_check_mm_hwv_irq_sta(struct hw_monitoring_test_context *ctx)
{
	u32 irq_sta;
	
	regmap_read(&ctx->mm_hwv_regmap->regmap, HWV_IRQ_STATUS, &irq_sta);
	
	if ((irq_sta & HWV_INT_TIMEOUT_TRIGGER) != 0) {
		ctx->mm_hwv_irq_triggered = true;
	}
}

static void hw_monitoring_test_init(struct kunit *test)
{
	struct hw_monitoring_test_context *ctx;

	ctx = kunit_kzalloc(test, sizeof(*ctx), GFP_KERNEL);
	KUNIT_ASSERT_NOT_ERR_OR_NULL(test, ctx);

	ctx->hwv_data[0] = (struct mock_regmap_data){.reg = HWV_IRQ_STATUS, .val = 0x0};
	ctx->mm_hwv_data[0] = (struct mock_regmap_data){.reg = HWV_IRQ_STATUS, .val = 0x0};

	ctx->hwv_regmap = mock_regmap_create(test, ctx->hwv_data, 1);
	ctx->mm_hwv_regmap = mock_regmap_create(test, ctx->mm_hwv_data, 1);

	KUNIT_ASSERT_NOT_ERR_OR_NULL(test, ctx->hwv_regmap);
	KUNIT_ASSERT_NOT_ERR_OR_NULL(test, ctx->mm_hwv_regmap);

	ctx->pdev = mock_platform_device_create(test);
	KUNIT_ASSERT_NOT_ERR_OR_NULL(test, ctx->pdev);

	ctx->hwv_irq = 100;
	ctx->hfrp_hwv_irq = 101;
	ctx->irq_handled = false;
	ctx->hwv_irq_triggered = false;
	ctx->mm_hwv_irq_triggered = false;

	mock_platform_device_set_irq(ctx->pdev, "hwv_irq", ctx->hwv_irq);
	mock_platform_device_set_irq(ctx->pdev, "hfrp_hwv_irq", ctx->hfrp_hwv_irq);

	test->priv = ctx;
}

static void test_hwv_irq_handler_basic(struct kunit *test)
{
	struct hw_monitoring_test_context *ctx = test->priv;
	irqreturn_t ret;

	ret = mock_hwv_irq_handler(ctx->hwv_irq, ctx);
	KUNIT_EXPECT_EQ(test, ret, IRQ_HANDLED);
	KUNIT_EXPECT_TRUE(test, ctx->irq_handled);
	KUNIT_EXPECT_TRUE(test, ctx->hwv_irq_triggered);
	KUNIT_EXPECT_FALSE(test, ctx->mm_hwv_irq_triggered);
}

static void test_hfrp_hwv_irq_handler(struct kunit *test)
{
	struct hw_monitoring_test_context *ctx = test->priv;
	irqreturn_t ret;

	ret = mock_hwv_irq_handler(ctx->hfrp_hwv_irq, ctx);
	KUNIT_EXPECT_EQ(test, ret, IRQ_HANDLED);
	KUNIT_EXPECT_TRUE(test, ctx->irq_handled);
	KUNIT_EXPECT_FALSE(test, ctx->hwv_irq_triggered);
	KUNIT_EXPECT_TRUE(test, ctx->mm_hwv_irq_triggered);
}

static void test_check_hwv_irq_sta_no_timeout(struct kunit *test)
{
	struct hw_monitoring_test_context *ctx = test->priv;

	mock_regmap_set_reg_value(ctx->hwv_regmap, HWV_IRQ_STATUS, 0x0);
	mock_check_hwv_irq_sta(ctx);
	KUNIT_EXPECT_FALSE(test, ctx->hwv_irq_triggered);
}

static void test_check_hwv_irq_sta_with_timeout(struct kunit *test)
{
	struct hw_monitoring_test_context *ctx = test->priv;

	mock_regmap_set_reg_value(ctx->hwv_regmap, HWV_IRQ_STATUS, HWV_INT_TIMEOUT_TRIGGER);
	mock_check_hwv_irq_sta(ctx);
	KUNIT_EXPECT_TRUE(test, ctx->hwv_irq_triggered);
}

static void test_check_mm_hwv_irq_sta_no_timeout(struct kunit *test)
{
	struct hw_monitoring_test_context *ctx = test->priv;

	mock_regmap_set_reg_value(ctx->mm_hwv_regmap, HWV_IRQ_STATUS, 0x0);
	mock_check_mm_hwv_irq_sta(ctx);
	KUNIT_EXPECT_FALSE(test, ctx->mm_hwv_irq_triggered);
}

static void test_check_mm_hwv_irq_sta_with_timeout(struct kunit *test)
{
	struct hw_monitoring_test_context *ctx = test->priv;

	mock_regmap_set_reg_value(ctx->mm_hwv_regmap, HWV_IRQ_STATUS, HWV_INT_TIMEOUT_TRIGGER);
	mock_check_mm_hwv_irq_sta(ctx);
	KUNIT_EXPECT_TRUE(test, ctx->mm_hwv_irq_triggered);
}

static void test_hwv_irq_status_register_access(struct kunit *test)
{
	struct hw_monitoring_test_context *ctx = test->priv;
	u32 val;
	int ret;

	mock_regmap_set_reg_value(ctx->hwv_regmap, HWV_IRQ_STATUS, 0x12345678);
	ret = regmap_read(&ctx->hwv_regmap->regmap, HWV_IRQ_STATUS, &val);
	KUNIT_EXPECT_EQ(test, ret, 0);
	KUNIT_EXPECT_EQ(test, val, 0x12345678);

	mock_regmap_set_reg_value(ctx->mm_hwv_regmap, HWV_IRQ_STATUS, 0x87654321);
	ret = regmap_read(&ctx->mm_hwv_regmap->regmap, HWV_IRQ_STATUS, &val);
	KUNIT_EXPECT_EQ(test, ret, 0);
	KUNIT_EXPECT_EQ(test, val, 0x87654321);
}

static void test_platform_device_irq_setup(struct kunit *test)
{
	struct hw_monitoring_test_context *ctx = test->priv;

	KUNIT_EXPECT_EQ(test, ctx->pdev->irq_hwv, ctx->hwv_irq);
	KUNIT_EXPECT_EQ(test, ctx->pdev->irq_hfrp_hwv, ctx->hfrp_hwv_irq);
}

static void test_hardware_violation_timeout_scenarios(struct kunit *test)
{
	struct hw_monitoring_test_context *ctx = test->priv;
	u32 timeout_patterns[] = {
		HWV_INT_TIMEOUT_TRIGGER,
		0x07FD0000,
		0x000007FD,
		0x07FD07FD,
		0xFFFFFFFF
	};
	int i;

	for (i = 0; i < ARRAY_SIZE(timeout_patterns); i++) {
		ctx->hwv_irq_triggered = false;
		ctx->mm_hwv_irq_triggered = false;

		mock_regmap_set_reg_value(ctx->hwv_regmap, HWV_IRQ_STATUS, timeout_patterns[i]);
		mock_check_hwv_irq_sta(ctx);

		if ((timeout_patterns[i] & HWV_INT_TIMEOUT_TRIGGER) != 0) {
			KUNIT_EXPECT_TRUE(test, ctx->hwv_irq_triggered);
		} else {
			KUNIT_EXPECT_FALSE(test, ctx->hwv_irq_triggered);
		}

		mock_regmap_set_reg_value(ctx->mm_hwv_regmap, HWV_IRQ_STATUS, timeout_patterns[i]);
		mock_check_mm_hwv_irq_sta(ctx);

		if ((timeout_patterns[i] & HWV_INT_TIMEOUT_TRIGGER) != 0) {
			KUNIT_EXPECT_TRUE(test, ctx->mm_hwv_irq_triggered);
		} else {
			KUNIT_EXPECT_FALSE(test, ctx->mm_hwv_irq_triggered);
		}
	}
}

static void test_regmap_error_handling_hwv(struct kunit *test)
{
	struct hw_monitoring_test_context *ctx = test->priv;
	u32 val;
	int ret;

	mock_regmap_set_read_result(ctx->hwv_regmap, -EIO);
	ret = regmap_read(&ctx->hwv_regmap->regmap, HWV_IRQ_STATUS, &val);
	KUNIT_EXPECT_EQ(test, ret, -EIO);

	mock_regmap_set_read_result(ctx->mm_hwv_regmap, -EBUSY);
	ret = regmap_read(&ctx->mm_hwv_regmap->regmap, HWV_IRQ_STATUS, &val);
	KUNIT_EXPECT_EQ(test, ret, -EBUSY);
}

static struct kunit_case hw_monitoring_test_cases[] = {
	KUNIT_CASE(test_hwv_irq_handler_basic),
	KUNIT_CASE(test_hfrp_hwv_irq_handler),
	KUNIT_CASE(test_check_hwv_irq_sta_no_timeout),
	KUNIT_CASE(test_check_hwv_irq_sta_with_timeout),
	KUNIT_CASE(test_check_mm_hwv_irq_sta_no_timeout),
	KUNIT_CASE(test_check_mm_hwv_irq_sta_with_timeout),
	KUNIT_CASE(test_hwv_irq_status_register_access),
	KUNIT_CASE(test_platform_device_irq_setup),
	KUNIT_CASE(test_hardware_violation_timeout_scenarios),
	KUNIT_CASE(test_regmap_error_handling_hwv),
	{}
};

static struct kunit_suite hw_monitoring_test_suite = {
	.name = "mtk-hw-monitoring",
	.init = hw_monitoring_test_init,
	.test_cases = hw_monitoring_test_cases,
};

kunit_test_suite(hw_monitoring_test_suite);

MODULE_DESCRIPTION("MediaTek Hardware Monitoring Tests");
MODULE_LICENSE("GPL");
