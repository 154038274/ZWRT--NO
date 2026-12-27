#include <linux/module.h>
#include <linux/mtd/mtd.h>
#include <linux/mtd/concat.h>
#include <linux/of.h>

static int __init d847_join_init(void)
{
	static const char * const parsers[] = { NULL };
	struct mtd_info *parts[2], *joined;
	int err = -EINVAL;

	if (!of_machine_is_compatible("skyworth,sk-d847"))
		return -ENODEV;
	parts[0] = get_mtd_device_nm("d847-data");
	if (IS_ERR(parts[0]))
		return PTR_ERR(parts[0]);
	parts[1] = get_mtd_device_nm("d847-extra");
	if (IS_ERR(parts[1])) {
		err = PTR_ERR(parts[1]);
		goto put_data;
	}
	if (mtd_get_master(parts[0]) != mtd_get_master(parts[1]) ||
	    mtd_get_master_ofs(parts[0], 0) != 0x5c00000 ||
	    mtd_get_master_ofs(parts[1], 0) != 0x1a00000 ||
	    parts[0]->size != 0x9000000 || parts[1]->size != 0x2800000 ||
	    !(parts[0]->flags & parts[1]->flags & MTD_WRITEABLE))
		goto put_extra;
	joined = mtd_concat_create(parts, 2, "d847-combined");
	if (!joined) {
		err = -ENOMEM;
		goto put_extra;
	}
	joined->owner = THIS_MODULE;
	err = mtd_device_parse_register(joined, parsers, NULL, NULL, 0);
	if (!err)
		return 0;
	mtd_concat_destroy(joined);
put_extra:
	put_mtd_device(parts[1]);
put_data:
	put_mtd_device(parts[0]);
	return err;
}
module_init(d847_join_init);
MODULE_LICENSE("GPL");
