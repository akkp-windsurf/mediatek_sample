/*
 * KUnit tests for MediaTek suspend/resume functionality
 */

#include <kunit/test.h>
#include <linux/pm_domain.h>
#include <linux/pm_runtime.h>
#include <linux/device.h>
#include <linux/atomic.h>
#include "test-common.h"
#include "../mtk-pd-chk.h"

struct suspend_resume_test_context {
	struct mock_genpd *genpds[10];
	struct device *devices[10];
	struct pdchk_ops test_ops;
	atomic_t check_enabled;
	bool suspend_blocked;
	bool resume_completed;
	int active_pd_count;
	int usage_counts[10];
};

static u32 test_get_pd_pwr_status(int pd_id)
{
	struct suspend_resume_test_context *ctx = 
		container_of(&pd_id, struct suspend_resume_test_context, active_pd_count);
	
	if (pd_id < 0 || pd_id >= 10)
		return 0;
		
	return ctx->genpds[pd_id]->power_on ? 1 : 0;
}

static int *test_get_off_mtcmos_id(void)
{
	static int off_ids[] = {0, 1, 2, 3, 4, -1};
	return off_ids;
}

static bool test_is_mtcmos_chk_bug_on(void)
{
	return false;
}

static bool test_is_suspend_retry_stop(bool reset_cnt)
{
	return false;
}

static int mock_pdchk_dev_pm_suspend(struct device *dev)
{
	struct suspend_resume_test_context *ctx = dev_get_drvdata(dev);
	int i;
	bool mtcmos_on = false;

	atomic_inc(&ctx->check_enabled);

	for (i = 0; i < 5; i++) {
		if (ctx->genpds[i]->power_on || ctx->usage_counts[i] > 0) {
			mtcmos_on = true;
			ctx->active_pd_count++;
		}
	}

	if (mtcmos_on) {
		ctx->suspend_blocked = true;
		return -1;
	}

	return 0;
}

static int mock_pdchk_dev_pm_resume(struct device *dev)
{
	struct suspend_resume_test_context *ctx = dev_get_drvdata(dev);

	atomic_dec(&ctx->check_enabled);
	ctx->resume_completed = true;

	return 0;
}

static void suspend_resume_test_init(struct kunit *test)
{
	struct suspend_resume_test_context *ctx;
	int i;

	ctx = kunit_kzalloc(test, sizeof(*ctx), GFP_KERNEL);
	KUNIT_ASSERT_NOT_ERR_OR_NULL(test, ctx);

	for (i = 0; i < 10; i++) {
		ctx->genpds[i] = mock_genpd_create(test, mock_pd_names[i % MOCK_PD_COUNT]);
		KUNIT_ASSERT_NOT_ERR_OR_NULL(test, ctx->genpds[i]);

		ctx->devices[i] = kunit_kzalloc(test, sizeof(struct device), GFP_KERNEL);
		KUNIT_ASSERT_NOT_ERR_OR_NULL(test, ctx->devices[i]);
		
		dev_set_drvdata(ctx->devices[i], ctx);
		ctx->usage_counts[i] = 0;
	}

	ctx->test_ops.get_pd_pwr_status = test_get_pd_pwr_status;
	ctx->test_ops.get_off_mtcmos_id = test_get_off_mtcmos_id;
	ctx->test_ops.is_mtcmos_chk_bug_on = test_is_mtcmos_chk_bug_on;
	ctx->test_ops.is_suspend_retry_stop = test_is_suspend_retry_stop;

	atomic_set(&ctx->check_enabled, 0);
	ctx->suspend_blocked = false;
	ctx->resume_completed = false;
	ctx->active_pd_count = 0;

	test->priv = ctx;
}

static void test_suspend_with_all_power_domains_off(struct kunit *test)
{
	struct suspend_resume_test_context *ctx = test->priv;
	int ret;
	int i;

	for (i = 0; i < 5; i++) {
		mock_genpd_set_power_state(ctx->genpds[i], false);
		ctx->usage_counts[i] = 0;
	}

	ret = mock_pdchk_dev_pm_suspend(ctx->devices[0]);
	KUNIT_EXPECT_EQ(test, ret, 0);
	KUNIT_EXPECT_FALSE(test, ctx->suspend_blocked);
	KUNIT_EXPECT_EQ(test, atomic_read(&ctx->check_enabled), 1);
}

static void test_suspend_blocked_by_active_power_domain(struct kunit *test)
{
	struct suspend_resume_test_context *ctx = test->priv;
	int ret;
	int i;

	for (i = 0; i < 4; i++) {
		mock_genpd_set_power_state(ctx->genpds[i], false);
		ctx->usage_counts[i] = 0;
	}
	
	mock_genpd_set_power_state(ctx->genpds[4], true);
	ctx->usage_counts[4] = 0;

	ret = mock_pdchk_dev_pm_suspend(ctx->devices[0]);
	KUNIT_EXPECT_EQ(test, ret, -1);
	KUNIT_EXPECT_TRUE(test, ctx->suspend_blocked);
	KUNIT_EXPECT_GT(test, ctx->active_pd_count, 0);
}

static void test_suspend_blocked_by_usage_count(struct kunit *test)
{
	struct suspend_resume_test_context *ctx = test->priv;
	int ret;
	int i;

	for (i = 0; i < 5; i++) {
		mock_genpd_set_power_state(ctx->genpds[i], false);
		ctx->usage_counts[i] = 0;
	}
	
	ctx->usage_counts[2] = 1;

	ret = mock_pdchk_dev_pm_suspend(ctx->devices[0]);
	KUNIT_EXPECT_EQ(test, ret, -1);
	KUNIT_EXPECT_TRUE(test, ctx->suspend_blocked);
	KUNIT_EXPECT_GT(test, ctx->active_pd_count, 0);
}

static void test_resume_functionality(struct kunit *test)
{
	struct suspend_resume_test_context *ctx = test->priv;
	int ret;

	atomic_set(&ctx->check_enabled, 1);

	ret = mock_pdchk_dev_pm_resume(ctx->devices[0]);
	KUNIT_EXPECT_EQ(test, ret, 0);
	KUNIT_EXPECT_TRUE(test, ctx->resume_completed);
	KUNIT_EXPECT_EQ(test, atomic_read(&ctx->check_enabled), 0);
}

static void test_suspend_resume_cycle(struct kunit *test)
{
	struct suspend_resume_test_context *ctx = test->priv;
	int ret;
	int i;

	for (i = 0; i < 5; i++) {
		mock_genpd_set_power_state(ctx->genpds[i], false);
		ctx->usage_counts[i] = 0;
	}

	ret = mock_pdchk_dev_pm_suspend(ctx->devices[0]);
	KUNIT_EXPECT_EQ(test, ret, 0);
	KUNIT_EXPECT_EQ(test, atomic_read(&ctx->check_enabled), 1);

	ret = mock_pdchk_dev_pm_resume(ctx->devices[0]);
	KUNIT_EXPECT_EQ(test, ret, 0);
	KUNIT_EXPECT_EQ(test, atomic_read(&ctx->check_enabled), 0);
	KUNIT_EXPECT_TRUE(test, ctx->resume_completed);
}

static void test_multiple_suspend_attempts(struct kunit *test)
{
	struct suspend_resume_test_context *ctx = test->priv;
	int ret;
	int i;

	mock_genpd_set_power_state(ctx->genpds[0], true);
	for (i = 1; i < 5; i++) {
		mock_genpd_set_power_state(ctx->genpds[i], false);
		ctx->usage_counts[i] = 0;
	}

	ret = mock_pdchk_dev_pm_suspend(ctx->devices[0]);
	KUNIT_EXPECT_EQ(test, ret, -1);
	KUNIT_EXPECT_TRUE(test, ctx->suspend_blocked);

	ctx->suspend_blocked = false;
	ctx->active_pd_count = 0;
	mock_genpd_set_power_state(ctx->genpds[0], false);

	ret = mock_pdchk_dev_pm_suspend(ctx->devices[0]);
	KUNIT_EXPECT_EQ(test, ret, 0);
	KUNIT_EXPECT_FALSE(test, ctx->suspend_blocked);
}

static void test_power_domain_validation_during_suspend(struct kunit *test)
{
	struct suspend_resume_test_context *ctx = test->priv;
	int *off_ids;
	int i;

	off_ids = ctx->test_ops.get_off_mtcmos_id();
	KUNIT_ASSERT_NOT_ERR_OR_NULL(test, off_ids);

	for (i = 0; off_ids[i] != -1; i++) {
		int pd_id = off_ids[i];
		if (pd_id < 10) {
			mock_genpd_set_power_state(ctx->genpds[pd_id], false);
			KUNIT_EXPECT_EQ(test, ctx->test_ops.get_pd_pwr_status(pd_id), 0);
		}
	}
}

static void test_atomic_check_enabled_counter(struct kunit *test)
{
	struct suspend_resume_test_context *ctx = test->priv;
	int initial_count, suspend_count, resume_count;
	int i;

	for (i = 0; i < 5; i++) {
		mock_genpd_set_power_state(ctx->genpds[i], false);
		ctx->usage_counts[i] = 0;
	}

	initial_count = atomic_read(&ctx->check_enabled);
	KUNIT_EXPECT_EQ(test, initial_count, 0);

	mock_pdchk_dev_pm_suspend(ctx->devices[0]);
	suspend_count = atomic_read(&ctx->check_enabled);
	KUNIT_EXPECT_EQ(test, suspend_count, initial_count + 1);

	mock_pdchk_dev_pm_resume(ctx->devices[0]);
	resume_count = atomic_read(&ctx->check_enabled);
	KUNIT_EXPECT_EQ(test, resume_count, initial_count);
}

static void test_power_domain_restoration_during_resume(struct kunit *test)
{
	struct suspend_resume_test_context *ctx = test->priv;
	int ret;
	int i;

	for (i = 0; i < 5; i++) {
		mock_genpd_set_power_state(ctx->genpds[i], false);
		ctx->usage_counts[i] = 0;
	}

	ret = mock_pdchk_dev_pm_suspend(ctx->devices[0]);
	KUNIT_EXPECT_EQ(test, ret, 0);

	for (i = 0; i < 3; i++) {
		mock_genpd_set_power_state(ctx->genpds[i], true);
	}

	ret = mock_pdchk_dev_pm_resume(ctx->devices[0]);
	KUNIT_EXPECT_EQ(test, ret, 0);
	KUNIT_EXPECT_TRUE(test, ctx->resume_completed);

	for (i = 0; i < 3; i++) {
		KUNIT_EXPECT_EQ(test, ctx->test_ops.get_pd_pwr_status(i), 1);
	}
}

static struct kunit_case suspend_resume_test_cases[] = {
	KUNIT_CASE(test_suspend_with_all_power_domains_off),
	KUNIT_CASE(test_suspend_blocked_by_active_power_domain),
	KUNIT_CASE(test_suspend_blocked_by_usage_count),
	KUNIT_CASE(test_resume_functionality),
	KUNIT_CASE(test_suspend_resume_cycle),
	KUNIT_CASE(test_multiple_suspend_attempts),
	KUNIT_CASE(test_power_domain_validation_during_suspend),
	KUNIT_CASE(test_atomic_check_enabled_counter),
	KUNIT_CASE(test_power_domain_restoration_during_resume),
	{}
};

static struct kunit_suite suspend_resume_test_suite = {
	.name = "mtk-suspend-resume",
	.init = suspend_resume_test_init,
	.test_cases = suspend_resume_test_cases,
};

kunit_test_suite(suspend_resume_test_suite);

MODULE_DESCRIPTION("MediaTek Suspend/Resume Tests");
MODULE_LICENSE("GPL");
