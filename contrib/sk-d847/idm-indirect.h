/* SPDX-License-Identifier: GPL-2.0-only */
static int zx_pp_indr_setup_cb(struct net_device *dev, struct Qdisc *sch,
			       void *cb_priv, enum tc_setup_type type,
			       void *type_data, void *data,
			       void (*cleanup)(struct flow_block_cb *block_cb))
{
	struct zx_pp_offload *offload = cb_priv;
	struct zx_eth *eth = offload ? offload->eth : NULL;
	struct flow_block_offload *f = type_data;
	struct flow_block_cb *block_cb;
	struct zx_pp_block_ctx *ctx;
	const struct nf_flowtable *ft;

	if (!offload || !eth || !eth->idm_ready || type != TC_SETUP_FT ||
	    zx_idm_slot(dev) < 0)
		return -EOPNOTSUPP;

	switch (f->command) {
	case FLOW_BLOCK_BIND:
		mutex_lock(&offload->lock);
		block_cb = flow_block_cb_lookup(f->block, zx_pp_offload_block_cb,
						dev);
		if (!block_cb) {
			ctx = kzalloc(sizeof(*ctx), GFP_KERNEL);
			if (!ctx) {
				mutex_unlock(&offload->lock);
				return -ENOMEM;
			}
			ft = container_of(f->block, struct nf_flowtable,
					  flow_block);
			ctx->eth = eth;
			ctx->block = f->block;
			ctx->is_bridge = ft->type &&
					 ft->type->family == NFPROTO_BRIDGE;
			ctx->is_indr = true;
			ctx->ifindex = dev->ifindex;
			block_cb = flow_indr_block_cb_alloc(zx_pp_offload_block_cb,
							    dev, ctx,
							    zx_pp_block_ctx_release,
							    f, dev, sch, data,
							    offload, cleanup);
			if (IS_ERR(block_cb)) {
				int err = PTR_ERR(block_cb);

				kfree(ctx);
				mutex_unlock(&offload->lock);
				return err;
			}
			flow_block_cb_incref(block_cb);
			flow_block_cb_add(block_cb, f);
			list_add_tail(&block_cb->driver_list,
				      &offload->block_cb_list);
		} else {
			flow_block_cb_incref(block_cb);
		}
		mutex_unlock(&offload->lock);
		return 0;

	case FLOW_BLOCK_UNBIND:
		mutex_lock(&offload->lock);
		block_cb = flow_block_cb_lookup(f->block, zx_pp_offload_block_cb,
						dev);
		if (!block_cb) {
			mutex_unlock(&offload->lock);
			return -ENOENT;
		}
		if (flow_block_cb_decref(block_cb) == 0) {
			zx_pp_flush_block_locked(offload, f->block, true,
						 dev->ifindex);
			list_del_init(&block_cb->driver_list);
			flow_indr_block_cb_remove(block_cb, f);
		}
		mutex_unlock(&offload->lock);
		return 0;

	default:
		return -EOPNOTSUPP;
	}
}
