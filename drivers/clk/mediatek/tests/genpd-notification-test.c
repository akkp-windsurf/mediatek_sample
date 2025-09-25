/*
 * KUnit tests for MediaTek GENPD notification handling
 */

#include <kunit/test.h>
#include <linux/pm_domain.h>
#include <linux/notifier.h>
#include <linux/atomic.h>
#include "test-common.h"
#include "../mtk-pd-chk.h"

#define POWER_ON_STA 1
#define POWER_OFF_STA 0

struct genpd_notification_test_context {
	struct mock_genpd *genpds[10];
	struct notifier_block notifiers[10];
	bool pd_evt[10];
	atomic_t check_enabled;
	int notification_count[4];
	int last_notification_type;
	int last_pd_id;
	bool debug_dump_called;
	bool log_dump_called;
	bool trace_event_called;
};

static void mock_pd_debug_dump(unsigned int id, unsigned int pwr_sta)
{
	struct genpd_notification_test_context *ctx = 
		container_of(&id, struct genpd_notification_test_context, last_pd_id);
	ctx->debug_dump_called = true;
	ctx->last_pd_id = id;
}

static void mock_pd_log_dump(unsigned int id, unsigned int pwr_sta)
{
	struct genpd_notification_test_context *ctx = 
		container_of(&id, struct genpd_notification_test_context, last_pd_id);
	ctx->log_dump_called = true;
	ctx->last_pd_id = id;
}

static void mock_pdchk_trace_power_event(unsigned int id, unsigned int pwr_sta)
{
	struct genpd_notification_test_context *ctx = 
		container_of(&id, struct genpd_notification_test_context, last_pd_id);
	ctx->trace_event_called = true;
	ctx->last_pd_id = id;
}

static int mock_mtk_pd_dbg_dump(struct notifier_block *nb,
				unsigned long flags, void *data)
{
	struct genpd_notification_test_context *ctx = 
		container_of(nb, struct genpd_notification_test_context, notifiers[nb->priority]);
	int pd_id = nb->priority;

	ctx->last_notification_type = flags;
	ctx->last_pd_id = pd_id;

	switch (flags) {
	case GENPD_NOTIFY_PRE_ON:
		ctx->pd_evt[pd_id] = POWER_ON_STA;
		ctx->notification_count[0]++;
		if (atomic_read(&ctx->check_enabled)) {
		}
		break;
	case GENPD_NOTIFY_PRE_OFF:
		ctx->pd_evt[pd_id] = POWER_OFF_STA;
		ctx->notification_count[1]++;
		if (atomic_read(&ctx->check_enabled)) {
		}
		break;
	case GENPD_NOTIFY_ON:
		ctx->notification_count[2]++;
		if (ctx->pd_evt[pd_id] == POWER_OFF_STA) {
			mock_pd_debug_dump(pd_id, POWER_ON_STA);
		}
		if (ctx->pd_evt[pd_id] == POWER_ON_STA) {
			mock_pd_log_dump(pd_id, POWER_ON_STA);
		}
		mock_pdchk_trace_power_event(pd_id, POWER_ON_STA);
		break;
	case GENPD_NOTIFY_OFF:
		ctx->notification_count[3]++;
		if (ctx->pd_evt[pd_id] == POWER_ON_STA) {
			mock_pd_debug_dump(pd_id, POWER_OFF_STA);
		}
		if (ctx->pd_evt[pd_id] == POWER_OFF_STA) {
			mock_pd_log_dump(pd_id, POWER_OFF_STA);
		}
		mock_pdchk_trace_power_event(pd_id, POWER_OFF_STA);
		break;
	default:
		break;
	}

	return NOTIFY_OK;
}

static void genpd_notification_test_init(struct kunit *test)
{
	struct genpd_notification_test_context *ctx;
	int i;

	ctx = kunit_kzalloc(test, sizeof(*ctx), GFP_KERNEL);
	KUNIT_ASSERT_NOT_ERR_OR_NULL(test, ctx);

	for (i = 0; i < 10; i++) {
		ctx->genpds[i] = mock_genpd_create(test, mock_pd_names[i % MOCK_PD_COUNT]);
		KUNIT_ASSERT_NOT_ERR_OR_NULL(test, ctx->genpds[i]);

		ctx->notifiers[i].notifier_call = mock_mtk_pd_dbg_dump;
		ctx->notifiers[i].priority = i;
		ctx->pd_evt[i] = POWER_OFF_STA;
	}

	atomic_set(&ctx->check_enabled, 0);
	ctx->last_notification_type = -1;
	ctx->last_pd_id = -1;
	ctx->debug_dump_called = false;
	ctx->log_dump_called = false;
	ctx->trace_event_called = false;

	for (i = 0; i < 4; i++) {
		ctx->notification_count[i] = 0;
	}

	test->priv = ctx;
}

static void test_genpd_notify_pre_on(struct kunit *test)
{
	struct genpd_notification_test_context *ctx = test->priv;
	int ret;
	int pd_id = 0;

	ret = mock_mtk_pd_dbg_dump(&ctx->notifiers[pd_id], GENPD_NOTIFY_PRE_ON, NULL);
	KUNIT_EXPECT_EQ(test, ret, NOTIFY_OK);
	KUNIT_EXPECT_EQ(test, ctx->last_notification_type, GENPD_NOTIFY_PRE_ON);
	KUNIT_EXPECT_EQ(test, ctx->last_pd_id, pd_id);
	KUNIT_EXPECT_EQ(test, ctx->pd_evt[pd_id], POWER_ON_STA);
	KUNIT_EXPECT_EQ(test, ctx->notification_count[0], 1);
}

static void test_genpd_notify_pre_off(struct kunit *test)
{
	struct genpd_notification_test_context *ctx = test->priv;
	int ret;
	int pd_id = 1;

	ret = mock_mtk_pd_dbg_dump(&ctx->notifiers[pd_id], GENPD_NOTIFY_PRE_OFF, NULL);
	KUNIT_EXPECT_EQ(test, ret, NOTIFY_OK);
	KUNIT_EXPECT_EQ(test, ctx->last_notification_type, GENPD_NOTIFY_PRE_OFF);
	KUNIT_EXPECT_EQ(test, ctx->last_pd_id, pd_id);
	KUNIT_EXPECT_EQ(test, ctx->pd_evt[pd_id], POWER_OFF_STA);
	KUNIT_EXPECT_EQ(test, ctx->notification_count[1], 1);
}

static void test_genpd_notify_on_after_pre_off(struct kunit *test)
{
	struct genpd_notification_test_context *ctx = test->priv;
	int ret;
	int pd_id = 2;

	ctx->pd_evt[pd_id] = POWER_OFF_STA;

	ret = mock_mtk_pd_dbg_dump(&ctx->notifiers[pd_id], GENPD_NOTIFY_ON, NULL);
	KUNIT_EXPECT_EQ(test, ret, NOTIFY_OK);
	KUNIT_EXPECT_EQ(test, ctx->last_notification_type, GENPD_NOTIFY_ON);
	KUNIT_EXPECT_EQ(test, ctx->last_pd_id, pd_id);
	KUNIT_EXPECT_TRUE(test, ctx->debug_dump_called);
	KUNIT_EXPECT_TRUE(test, ctx->trace_event_called);
	KUNIT_EXPECT_EQ(test, ctx->notification_count[2], 1);
}

static void test_genpd_notify_on_after_pre_on(struct kunit *test)
{
	struct genpd_notification_test_context *ctx = test->priv;
	int ret;
	int pd_id = 3;

	ctx->pd_evt[pd_id] = POWER_ON_STA;
	ctx->log_dump_called = false;
	ctx->trace_event_called = false;

	ret = mock_mtk_pd_dbg_dump(&ctx->notifiers[pd_id], GENPD_NOTIFY_ON, NULL);
	KUNIT_EXPECT_EQ(test, ret, NOTIFY_OK);
	KUNIT_EXPECT_EQ(test, ctx->last_notification_type, GENPD_NOTIFY_ON);
	KUNIT_EXPECT_EQ(test, ctx->last_pd_id, pd_id);
	KUNIT_EXPECT_TRUE(test, ctx->log_dump_called);
	KUNIT_EXPECT_TRUE(test, ctx->trace_event_called);
	KUNIT_EXPECT_EQ(test, ctx->notification_count[2], 1);
}

static void test_genpd_notify_off_after_pre_on(struct kunit *test)
{
	struct genpd_notification_test_context *ctx = test->priv;
	int ret;
	int pd_id = 4;

	ctx->pd_evt[pd_id] = POWER_ON_STA;
	ctx->debug_dump_called = false;
	ctx->trace_event_called = false;

	ret = mock_mtk_pd_dbg_dump(&ctx->notifiers[pd_id], GENPD_NOTIFY_OFF, NULL);
	KUNIT_EXPECT_EQ(test, ret, NOTIFY_OK);
	KUNIT_EXPECT_EQ(test, ctx->last_notification_type, GENPD_NOTIFY_OFF);
	KUNIT_EXPECT_EQ(test, ctx->last_pd_id, pd_id);
	KUNIT_EXPECT_TRUE(test, ctx->debug_dump_called);
	KUNIT_EXPECT_TRUE(test, ctx->trace_event_called);
	KUNIT_EXPECT_EQ(test, ctx->notification_count[3], 1);
}

static void test_genpd_notify_off_after_pre_off(struct kunit *test)
{
	struct genpd_notification_test_context *ctx = test->priv;
	int ret;
	int pd_id = 5;

	ctx->pd_evt[pd_id] = POWER_OFF_STA;
	ctx->log_dump_called = false;
	ctx->trace_event_called = false;

	ret = mock_mtk_pd_dbg_dump(&ctx->notifiers[pd_id], GENPD_NOTIFY_OFF, NULL);
	KUNIT_EXPECT_EQ(test, ret, NOTIFY_OK);
	KUNIT_EXPECT_EQ(test, ctx->last_notification_type, GENPD_NOTIFY_OFF);
	KUNIT_EXPECT_EQ(test, ctx->last_pd_id, pd_id);
	KUNIT_EXPECT_TRUE(test, ctx->log_dump_called);
	KUNIT_EXPECT_TRUE(test, ctx->trace_event_called);
	KUNIT_EXPECT_EQ(test, ctx->notification_count[3], 1);
}

static void test_genpd_notification_sequence(struct kunit *test)
{
	struct genpd_notification_test_context *ctx = test->priv;
	int pd_id = 6;

	mock_mtk_pd_dbg_dump(&ctx->notifiers[pd_id], GENPD_NOTIFY_PRE_ON, NULL);
	KUNIT_EXPECT_EQ(test, ctx->pd_evt[pd_id], POWER_ON_STA);

	mock_mtk_pd_dbg_dump(&ctx->notifiers[pd_id], GENPD_NOTIFY_ON, NULL);
	KUNIT_EXPECT_TRUE(test, ctx->log_dump_called);

	ctx->log_dump_called = false;
	mock_mtk_pd_dbg_dump(&ctx->notifiers[pd_id], GENPD_NOTIFY_PRE_OFF, NULL);
	KUNIT_EXPECT_EQ(test, ctx->pd_evt[pd_id], POWER_OFF_STA);

	mock_mtk_pd_dbg_dump(&ctx->notifiers[pd_id], GENPD_NOTIFY_OFF, NULL);
	KUNIT_EXPECT_TRUE(test, ctx->log_dump_called);
}

static void test_multiple_power_domains_notifications(struct kunit *test)
{
	struct genpd_notification_test_context *ctx = test->priv;
	int i;

	for (i = 0; i < 5; i++) {
		mock_mtk_pd_dbg_dump(&ctx->notifiers[i], GENPD_NOTIFY_PRE_ON, NULL);
		KUNIT_EXPECT_EQ(test, ctx->pd_evt[i], POWER_ON_STA);
	}

	KUNIT_EXPECT_EQ(test, ctx->notification_count[0], 5);

	for (i = 0; i < 5; i++) {
		mock_mtk_pd_dbg_dump(&ctx->notifiers[i], GENPD_NOTIFY_ON, NULL);
	}

	KUNIT_EXPECT_EQ(test, ctx->notification_count[2], 5);
}

static void test_check_enabled_during_notifications(struct kunit *test)
{
	struct genpd_notification_test_context *ctx = test->priv;
	int pd_id = 7;

	atomic_set(&ctx->check_enabled, 1);

	mock_mtk_pd_dbg_dump(&ctx->notifiers[pd_id], GENPD_NOTIFY_PRE_ON, NULL);
	KUNIT_EXPECT_EQ(test, ctx->pd_evt[pd_id], POWER_ON_STA);

	mock_mtk_pd_dbg_dump(&ctx->notifiers[pd_id], GENPD_NOTIFY_PRE_OFF, NULL);
	KUNIT_EXPECT_EQ(test, ctx->pd_evt[pd_id], POWER_OFF_STA);

	atomic_set(&ctx->check_enabled, 0);
}

static void test_unknown_notification_type(struct kunit *test)
{
	struct genpd_notification_test_context *ctx = test->priv;
	int ret;
	int pd_id = 8;
	unsigned long unknown_flag = 999;

	ret = mock_mtk_pd_dbg_dump(&ctx->notifiers[pd_id], unknown_flag, NULL);
	KUNIT_EXPECT_EQ(test, ret, NOTIFY_OK);
	KUNIT_EXPECT_EQ(test, ctx->last_notification_type, unknown_flag);
	KUNIT_EXPECT_EQ(test, ctx->last_pd_id, pd_id);
}

static struct kunit_case genpd_notification_test_cases[] = {
	KUNIT_CASE(test_genpd_notify_pre_on),
	KUNIT_CASE(test_genpd_notify_pre_off),
	KUNIT_CASE(test_genpd_notify_on_after_pre_off),
	KUNIT_CASE(test_genpd_notify_on_after_pre_on),
	KUNIT_CASE(test_genpd_notify_off_after_pre_on),
	KUNIT_CASE(test_genpd_notify_off_after_pre_off),
	KUNIT_CASE(test_genpd_notification_sequence),
	KUNIT_CASE(test_multiple_power_domains_notifications),
	KUNIT_CASE(test_check_enabled_during_notifications),
	KUNIT_CASE(test_unknown_notification_type),
	{}
};

static struct kunit_suite genpd_notification_test_suite = {
	.name = "mtk-genpd-notification",
	.init = genpd_notification_test_init,
	.test_cases = genpd_notification_test_cases,
};

kunit_test_suite(genpd_notification_test_suite);

MODULE_DESCRIPTION("MediaTek GENPD Notification Tests");
MODULE_LICENSE("GPL");
