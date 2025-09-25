/*
 * KUnit tests for MediaTek clock gate management
 */

#include <kunit/test.h>
#include <linux/clk-provider.h>
#include <linux/regmap.h>
#include <linux/of.h>
#include "test-common.h"
#include "../clk-gate.h"

struct clk_gate_test_context {
	struct mock_regmap *regmap;
	struct mock_regmap *hwv_regmap;
	struct mock_regmap_data regmap_data[10];
	struct mock_regmap_data hwv_regmap_data[10];
	struct device *dev;
	struct clk_onecell_data *clk_data;
};

static void clk_gate_test_init(struct kunit *test)
{
	struct clk_gate_test_context *ctx;

	ctx = kunit_kzalloc(test, sizeof(*ctx), GFP_KERNEL);
	KUNIT_ASSERT_NOT_ERR_OR_NULL(test, ctx);

	ctx->regmap_data[0] = (struct mock_regmap_data){.reg = 0x100, .val = 0x0};
	ctx->regmap_data[1] = (struct mock_regmap_data){.reg = 0x104, .val = 0x0};
	ctx->regmap_data[2] = (struct mock_regmap_data){.reg = 0x108, .val = 0x0};

	ctx->hwv_regmap_data[0] = (struct mock_regmap_data){.reg = 0x200, .val = 0x0};
	ctx->hwv_regmap_data[1] = (struct mock_regmap_data){.reg = 0x204, .val = 0x0};
	ctx->hwv_regmap_data[2] = (struct mock_regmap_data){.reg = 0x208, .val = 0x0};

	ctx->regmap = mock_regmap_create(test, ctx->regmap_data, 3);
	ctx->hwv_regmap = mock_regmap_create(test, ctx->hwv_regmap_data, 3);

	KUNIT_ASSERT_NOT_ERR_OR_NULL(test, ctx->regmap);
	KUNIT_ASSERT_NOT_ERR_OR_NULL(test, ctx->hwv_regmap);

	ctx->dev = kunit_kzalloc(test, sizeof(struct device), GFP_KERNEL);
	KUNIT_ASSERT_NOT_ERR_OR_NULL(test, ctx->dev);

	ctx->clk_data = kunit_kzalloc(test, sizeof(struct clk_onecell_data), GFP_KERNEL);
	KUNIT_ASSERT_NOT_ERR_OR_NULL(test, ctx->clk_data);

	test->priv = ctx;
}

static void test_mtk_clk_gate_structure(struct kunit *test)
{
	struct mtk_clk_gate gate;
	struct clk_hw *hw;

	memset(&gate, 0, sizeof(gate));
	gate.flags = CLK_SET_RATE_PARENT;
	gate.set_ofs = 0x100;
	gate.clr_ofs = 0x104;
	gate.sta_ofs = 0x108;
	gate.bit = 5;

	hw = &gate.hw;
	KUNIT_EXPECT_EQ(test, to_mtk_clk_gate(hw), &gate);
	KUNIT_EXPECT_EQ(test, gate.set_ofs, 0x100);
	KUNIT_EXPECT_EQ(test, gate.clr_ofs, 0x104);
	KUNIT_EXPECT_EQ(test, gate.sta_ofs, 0x108);
	KUNIT_EXPECT_EQ(test, gate.bit, 5);
}

static void test_mtk_gate_structure(struct kunit *test)
{
	struct mtk_gate_regs regs = {
		.sta_ofs = 0x108,
		.clr_ofs = 0x104,
		.set_ofs = 0x100,
	};
	struct mtk_gate gate = {
		.id = 1,
		.name = "test_gate",
		.parent_name = "test_parent",
		.regs = &regs,
		.shift = 5,
		.flags = CLK_SET_RATE_PARENT,
	};

	KUNIT_EXPECT_EQ(test, gate.id, 1);
	KUNIT_EXPECT_STREQ(test, gate.name, "test_gate");
	KUNIT_EXPECT_STREQ(test, gate.parent_name, "test_parent");
	KUNIT_EXPECT_EQ(test, gate.regs->sta_ofs, 0x108);
	KUNIT_EXPECT_EQ(test, gate.regs->clr_ofs, 0x104);
	KUNIT_EXPECT_EQ(test, gate.regs->set_ofs, 0x100);
	KUNIT_EXPECT_EQ(test, gate.shift, 5);
	KUNIT_EXPECT_EQ(test, gate.flags, CLK_SET_RATE_PARENT);
}

static void test_mtk_clk_register_gate_basic(struct kunit *test)
{
	struct clk_gate_test_context *ctx = test->priv;
	struct mtk_gate_regs regs = {
		.sta_ofs = 0x108,
		.clr_ofs = 0x104,
		.set_ofs = 0x100,
	};
	struct mtk_gate gate = {
		.id = 1,
		.name = "test_gate",
		.parent_name = "test_parent",
		.regs = &regs,
		.shift = 5,
		.ops = &mtk_clk_gate_ops_setclr,
		.flags = CLK_SET_RATE_PARENT,
	};
	struct clk *clk;

	clk = mtk_clk_register_gate(&gate, &ctx->regmap->regmap, ctx->dev);
	KUNIT_EXPECT_NOT_ERR_OR_NULL(test, clk);
}

static void test_mtk_clk_register_gate_hwv(struct kunit *test)
{
	struct clk_gate_test_context *ctx = test->priv;
	struct mtk_gate_regs regs = {
		.sta_ofs = 0x108,
		.clr_ofs = 0x104,
		.set_ofs = 0x100,
	};
	struct mtk_gate_regs hwv_regs = {
		.sta_ofs = 0x208,
		.clr_ofs = 0x204,
		.set_ofs = 0x200,
	};
	struct mtk_gate gate = {
		.id = 1,
		.name = "test_gate_hwv",
		.parent_name = "test_parent",
		.regs = &regs,
		.hwv_regs = &hwv_regs,
		.shift = 3,
		.ops = &mtk_clk_gate_ops_hwv,
		.flags = CLK_SET_RATE_PARENT,
	};
	struct clk *clk;

	clk = mtk_clk_register_gate_hwv(&gate, &ctx->regmap->regmap, 
					&ctx->hwv_regmap->regmap, ctx->dev);
	KUNIT_EXPECT_NOT_ERR_OR_NULL(test, clk);
}

static void test_mtk_clk_register_gates_multiple(struct kunit *test)
{
	struct clk_gate_test_context *ctx = test->priv;
	struct mtk_gate_regs regs = {
		.sta_ofs = 0x108,
		.clr_ofs = 0x104,
		.set_ofs = 0x100,
	};
	struct mtk_gate gates[] = {
		{
			.id = 0,
			.name = "gate0",
			.parent_name = "parent0",
			.regs = &regs,
			.shift = 0,
			.ops = &mtk_clk_gate_ops_setclr,
		},
		{
			.id = 1,
			.name = "gate1",
			.parent_name = "parent1",
			.regs = &regs,
			.shift = 1,
			.ops = &mtk_clk_gate_ops_setclr,
		},
		{
			.id = 2,
			.name = "gate2",
			.parent_name = "parent2",
			.regs = &regs,
			.shift = 2,
			.ops = &mtk_clk_mm_gate_ops,
		},
	};
	struct device_node *node;
	int ret;

	node = kunit_kzalloc(test, sizeof(struct device_node), GFP_KERNEL);
	KUNIT_ASSERT_NOT_ERR_OR_NULL(test, node);

	ctx->clk_data->clks = kunit_kcalloc(test, 3, sizeof(struct clk *), GFP_KERNEL);
	ctx->clk_data->clk_num = 3;

	ret = mtk_clk_register_gates_with_dev(node, gates, 3, ctx->clk_data, ctx->dev);
	KUNIT_EXPECT_EQ(test, ret, 0);
}

static void test_clock_operations_types(struct kunit *test)
{
	KUNIT_EXPECT_NOT_ERR_OR_NULL(test, &mtk_clk_gate_ops_setclr);
	KUNIT_EXPECT_NOT_ERR_OR_NULL(test, &mtk_clk_gate_ops_hwv);
	KUNIT_EXPECT_NOT_ERR_OR_NULL(test, &mtk_clk_mm_gate_ops);
	KUNIT_EXPECT_NOT_ERR_OR_NULL(test, &mtk_clk_gate_ops_setclr_dummy);
	KUNIT_EXPECT_NOT_ERR_OR_NULL(test, &mtk_clk_gate_ops_hwv_dummy);
}

static void test_regmap_integration(struct kunit *test)
{
	struct clk_gate_test_context *ctx = test->priv;
	u32 val;
	int ret;

	mock_regmap_set_reg_value(ctx->regmap, 0x100, 0x12345678);
	ret = regmap_read(&ctx->regmap->regmap, 0x100, &val);
	KUNIT_EXPECT_EQ(test, ret, 0);
	KUNIT_EXPECT_EQ(test, val, 0x12345678);

	ret = regmap_write(&ctx->regmap->regmap, 0x104, 0x87654321);
	KUNIT_EXPECT_EQ(test, ret, 0);
	KUNIT_EXPECT_EQ(test, mock_regmap_get_reg_value(ctx->regmap, 0x104), 0x87654321);
}

static void test_regmap_error_handling(struct kunit *test)
{
	struct clk_gate_test_context *ctx = test->priv;
	u32 val;
	int ret;

	mock_regmap_set_read_result(ctx->regmap, -EIO);
	ret = regmap_read(&ctx->regmap->regmap, 0x100, &val);
	KUNIT_EXPECT_EQ(test, ret, -EIO);

	mock_regmap_set_write_result(ctx->regmap, -EBUSY);
	ret = regmap_write(&ctx->regmap->regmap, 0x104, 0x12345678);
	KUNIT_EXPECT_EQ(test, ret, -EBUSY);
}

static struct kunit_case clk_gate_test_cases[] = {
	KUNIT_CASE(test_mtk_clk_gate_structure),
	KUNIT_CASE(test_mtk_gate_structure),
	KUNIT_CASE(test_mtk_clk_register_gate_basic),
	KUNIT_CASE(test_mtk_clk_register_gate_hwv),
	KUNIT_CASE(test_mtk_clk_register_gates_multiple),
	KUNIT_CASE(test_clock_operations_types),
	KUNIT_CASE(test_regmap_integration),
	KUNIT_CASE(test_regmap_error_handling),
	{}
};

static struct kunit_suite clk_gate_test_suite = {
	.name = "mtk-clk-gate",
	.init = clk_gate_test_init,
	.test_cases = clk_gate_test_cases,
};

kunit_test_suite(clk_gate_test_suite);

MODULE_DESCRIPTION("MediaTek Clock Gate Management Tests");
MODULE_LICENSE("GPL");
