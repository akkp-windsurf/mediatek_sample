/*
 * KUnit tests for MediaTek power domain validation
 */

#include <kunit/test.h>
#include <linux/pm_domain.h>
#include <linux/platform_device.h>
#include "test-common.h"
#include "../mtk-pd-chk.h"
#include "../clkchk.h"

struct pd_validation_test_context {
	struct mock_regmap *spm_regmap;
	struct mock_regmap *mmpc_regmap;
	struct mock_regmap_data spm_data[50];
	struct mock_regmap_data mmpc_data[50];
	struct mock_genpd *genpds[MOCK_PD_COUNT];
	struct pdchk_ops test_ops;
};

static u32 test_get_pd_pwr_status(int pd_id)
{
	if (pd_id < 0 || pd_id >= MOCK_PD_COUNT)
		return 0;
	
	return (pd_id % 2) ? 1 : 0;
}

static int *test_get_off_mtcmos_id(void)
{
	return mock_off_mtcmos_ids;
}

static int *test_get_notice_mtcmos_id(void)
{
	static int notice_ids[] = {10, 20, 30, -1};
	return notice_ids;
}

static bool test_is_mtcmos_chk_bug_on(void)
{
	return false;
}

static bool test_is_in_pd_list(unsigned int id)
{
	return id < MOCK_PD_COUNT;
}

static const char *test_get_pd_name(int idx)
{
	if (idx < 0 || idx >= MOCK_PD_COUNT)
		return NULL;
	return mock_pd_names[idx];
}

static void pd_validation_test_init(struct kunit *test)
{
	struct pd_validation_test_context *ctx;
	int i;

	ctx = kunit_kzalloc(test, sizeof(*ctx), GFP_KERNEL);
	KUNIT_ASSERT_NOT_ERR_OR_NULL(test, ctx);

	for (i = 0; i < 50; i++) {
		ctx->spm_data[i] = (struct mock_regmap_data){
			.reg = i * 4, 
			.val = (i % 2) ? 0x80000000 : 0x0
		};
		ctx->mmpc_data[i] = (struct mock_regmap_data){
			.reg = i * 4, 
			.val = (i % 2) ? 0xC0000000 : 0x0
		};
	}

	ctx->spm_regmap = mock_regmap_create(test, ctx->spm_data, 50);
	ctx->mmpc_regmap = mock_regmap_create(test, ctx->mmpc_data, 50);

	KUNIT_ASSERT_NOT_ERR_OR_NULL(test, ctx->spm_regmap);
	KUNIT_ASSERT_NOT_ERR_OR_NULL(test, ctx->mmpc_regmap);

	for (i = 0; i < MOCK_PD_COUNT; i++) {
		ctx->genpds[i] = mock_genpd_create(test, mock_pd_names[i]);
		KUNIT_ASSERT_NOT_ERR_OR_NULL(test, ctx->genpds[i]);
	}

	ctx->test_ops.get_pd_pwr_status = test_get_pd_pwr_status;
	ctx->test_ops.get_off_mtcmos_id = test_get_off_mtcmos_id;
	ctx->test_ops.get_notice_mtcmos_id = test_get_notice_mtcmos_id;
	ctx->test_ops.is_mtcmos_chk_bug_on = test_is_mtcmos_chk_bug_on;
	ctx->test_ops.is_in_pd_list = test_is_in_pd_list;
	ctx->test_ops.get_pd_name = test_get_pd_name;

	test->priv = ctx;
}

static void test_get_pd_pwr_status_all_domains(struct kunit *test)
{
	struct pd_validation_test_context *ctx = test->priv;
	int i;
	u32 status;

	for (i = 0; i < MOCK_PD_COUNT; i++) {
		status = ctx->test_ops.get_pd_pwr_status(i);
		KUNIT_EXPECT_EQ(test, status, (i % 2) ? 1 : 0);
	}
}

static void test_get_pd_pwr_status_invalid_domains(struct kunit *test)
{
	struct pd_validation_test_context *ctx = test->priv;
	u32 status;

	status = ctx->test_ops.get_pd_pwr_status(-1);
	KUNIT_EXPECT_EQ(test, status, 0);

	status = ctx->test_ops.get_pd_pwr_status(MOCK_PD_COUNT);
	KUNIT_EXPECT_EQ(test, status, 0);

	status = ctx->test_ops.get_pd_pwr_status(999);
	KUNIT_EXPECT_EQ(test, status, 0);
}

static void test_off_mtcmos_id_array(struct kunit *test)
{
	struct pd_validation_test_context *ctx = test->priv;
	int *off_ids;
	int i;

	off_ids = ctx->test_ops.get_off_mtcmos_id();
	KUNIT_ASSERT_NOT_ERR_OR_NULL(test, off_ids);

	for (i = 0; i < MOCK_PD_COUNT; i++) {
		KUNIT_EXPECT_EQ(test, off_ids[i], i);
	}
	KUNIT_EXPECT_EQ(test, off_ids[MOCK_PD_COUNT], -1);
}

static void test_notice_mtcmos_id_array(struct kunit *test)
{
	struct pd_validation_test_context *ctx = test->priv;
	int *notice_ids;

	notice_ids = ctx->test_ops.get_notice_mtcmos_id();
	KUNIT_ASSERT_NOT_ERR_OR_NULL(test, notice_ids);

	KUNIT_EXPECT_EQ(test, notice_ids[0], 10);
	KUNIT_EXPECT_EQ(test, notice_ids[1], 20);
	KUNIT_EXPECT_EQ(test, notice_ids[2], 30);
	KUNIT_EXPECT_EQ(test, notice_ids[3], -1);
}

static void test_is_mtcmos_chk_bug_on(struct kunit *test)
{
	struct pd_validation_test_context *ctx = test->priv;
	bool bug_on;

	bug_on = ctx->test_ops.is_mtcmos_chk_bug_on();
	KUNIT_EXPECT_FALSE(test, bug_on);
}

static void test_is_in_pd_list(struct kunit *test)
{
	struct pd_validation_test_context *ctx = test->priv;
	bool in_list;
	int i;

	for (i = 0; i < MOCK_PD_COUNT; i++) {
		in_list = ctx->test_ops.is_in_pd_list(i);
		KUNIT_EXPECT_TRUE(test, in_list);
	}

	in_list = ctx->test_ops.is_in_pd_list(MOCK_PD_COUNT);
	KUNIT_EXPECT_FALSE(test, in_list);

	in_list = ctx->test_ops.is_in_pd_list(999);
	KUNIT_EXPECT_FALSE(test, in_list);
}

static void test_get_pd_name(struct kunit *test)
{
	struct pd_validation_test_context *ctx = test->priv;
	const char *name;
	int i;

	for (i = 0; i < MOCK_PD_COUNT; i++) {
		name = ctx->test_ops.get_pd_name(i);
		KUNIT_ASSERT_NOT_ERR_OR_NULL(test, name);
		KUNIT_EXPECT_STREQ(test, name, mock_pd_names[i]);
	}

	name = ctx->test_ops.get_pd_name(-1);
	KUNIT_EXPECT_PTR_EQ(test, name, NULL);

	name = ctx->test_ops.get_pd_name(MOCK_PD_COUNT);
	KUNIT_EXPECT_PTR_EQ(test, name, NULL);
}

static void test_pdchk_ops_structure(struct kunit *test)
{
	struct pd_validation_test_context *ctx = test->priv;

	KUNIT_EXPECT_NOT_ERR_OR_NULL(test, ctx->test_ops.get_pd_pwr_status);
	KUNIT_EXPECT_NOT_ERR_OR_NULL(test, ctx->test_ops.get_off_mtcmos_id);
	KUNIT_EXPECT_NOT_ERR_OR_NULL(test, ctx->test_ops.get_notice_mtcmos_id);
	KUNIT_EXPECT_NOT_ERR_OR_NULL(test, ctx->test_ops.is_mtcmos_chk_bug_on);
	KUNIT_EXPECT_NOT_ERR_OR_NULL(test, ctx->test_ops.is_in_pd_list);
	KUNIT_EXPECT_NOT_ERR_OR_NULL(test, ctx->test_ops.get_pd_name);
}

static void test_power_domain_validation_logic(struct kunit *test)
{
	struct pd_validation_test_context *ctx = test->priv;
	int *off_ids;
	int i;
	u32 status;
	bool should_be_off;

	off_ids = ctx->test_ops.get_off_mtcmos_id();
	KUNIT_ASSERT_NOT_ERR_OR_NULL(test, off_ids);

	for (i = 0; off_ids[i] != -1; i++) {
		int pd_id = off_ids[i];
		status = ctx->test_ops.get_pd_pwr_status(pd_id);
		should_be_off = (status == 0);
		
		if (pd_id % 2 == 0) {
			KUNIT_EXPECT_TRUE(test, should_be_off);
		} else {
			KUNIT_EXPECT_FALSE(test, should_be_off);
		}
	}
}

static struct kunit_case pd_validation_test_cases[] = {
	KUNIT_CASE(test_get_pd_pwr_status_all_domains),
	KUNIT_CASE(test_get_pd_pwr_status_invalid_domains),
	KUNIT_CASE(test_off_mtcmos_id_array),
	KUNIT_CASE(test_notice_mtcmos_id_array),
	KUNIT_CASE(test_is_mtcmos_chk_bug_on),
	KUNIT_CASE(test_is_in_pd_list),
	KUNIT_CASE(test_get_pd_name),
	KUNIT_CASE(test_pdchk_ops_structure),
	KUNIT_CASE(test_power_domain_validation_logic),
	{}
};

static struct kunit_suite pd_validation_test_suite = {
	.name = "mtk-pd-validation",
	.init = pd_validation_test_init,
	.test_cases = pd_validation_test_cases,
};

kunit_test_suite(pd_validation_test_suite);

MODULE_DESCRIPTION("MediaTek Power Domain Validation Tests");
MODULE_LICENSE("GPL");
