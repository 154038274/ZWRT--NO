/* SPDX-License-Identifier: GPL-2.0-only */
static u32 zx_idm_key(int ifindex, u8 proto, __be16 sp, __be16 dp)
{
	return jhash_3words(ifindex, proto, ((u32)ntohs(sp) << 16) | ntohs(dp), 0);
}

static unsigned int zx_idm_ingress(void *priv, struct sk_buff *skb,
				   const struct nf_hook_state *state)
{
	struct zx_pp_offload *o = priv;
	struct zx_pp_flow_entry *e;
	const struct iphdr *ip = NULL;
	const struct ipv6hdr *ip6 = NULL;
	unsigned int off, len;
	__be16 sp, dp;
	u8 proto;
	u32 key;

	if (!READ_ONCE(idm_up) || !atomic_read(&o->up_wifi_flows) ||
	    !READ_ONCE(o->eth->idm_ready) ||
	    (skb->protocol != htons(ETH_P_IP) && skb->protocol != htons(ETH_P_IPV6)) ||
	    (skb->pkt_type != PACKET_HOST && skb->pkt_type != PACKET_OTHERHOST) ||
	    skb_vlan_tag_present(skb) ||
	    skb_is_gso(skb) || skb_shared(skb) || skb->len > ETH_DATA_LEN ||
	    skb->ip_summed == CHECKSUM_PARTIAL || !skb_mac_header_was_set(skb) ||
	    skb->data - skb_mac_header(skb) != ETH_HLEN)
		return NF_ACCEPT;
	off = skb->protocol == htons(ETH_P_IP) ? sizeof(*ip) : sizeof(*ip6);
	if (!pskb_may_pull(skb, off + sizeof(struct udphdr)))
		return NF_ACCEPT;
	proto = off == sizeof(*ip) ? ((struct iphdr *)skb->data)->protocol :
		((struct ipv6hdr *)skb->data)->nexthdr;
	len = skb->len - off;
	if (proto == IPPROTO_TCP) {
		const struct tcphdr *tcp;

		if (!pskb_may_pull(skb, off + sizeof(*tcp)))
			return NF_ACCEPT;
		tcp = (const struct tcphdr *)(skb->data + off);
		if (tcp->syn || tcp->fin || tcp->rst || tcp->doff < 5 ||
		    (tcp->doff << 2) > len)
			return NF_ACCEPT;
		sp = tcp->source;
		dp = tcp->dest;
	} else if (proto == IPPROTO_UDP) {
		const struct udphdr *udp = (const struct udphdr *)(skb->data + off);

		if (ntohs(udp->len) != len || !udp->check)
			return NF_ACCEPT;
		sp = udp->source;
		dp = udp->dest;
	} else {
		return NF_ACCEPT;
	}
	if (off == sizeof(*ip)) {
		ip = (const struct iphdr *)skb->data;
		if (ip->version != 4 || ip->ihl != 5 || ip_is_fragment(ip) ||
		    ip->ttl <= 1 || ntohs(ip->tot_len) != skb->len || ip_fast_csum(ip, 5))
			return NF_ACCEPT;
	} else {
		ip6 = (const struct ipv6hdr *)skb->data;
		if (ip6->version != 6 || ip6->hop_limit <= 1 ||
		    ntohs(ip6->payload_len) != len)
			return NF_ACCEPT;
	}
	key = zx_idm_key(state->in->ifindex, proto, sp, dp);
	hash_for_each_possible_rcu(o->up_wifi_ht, e, up_wifi_hnode, key) {
		if (e->in_ifindex != state->in->ifindex || e->is_ipv6 != !!ip6 ||
		    e->l4_proto != proto || e->sport_be != sp || e->dport_be != dp ||
		    (ip && (e->sip4_be != ip->saddr || e->dip4_be != ip->daddr)) ||
		    (ip6 && (!ipv6_addr_equal(&e->sip6, &ip6->saddr) ||
			     !ipv6_addr_equal(&e->dip6, &ip6->daddr))) ||
		    !ether_addr_equal(eth_hdr(skb)->h_dest, e->match_router_mac))
			continue;
		if (skb_linearize(skb))
			return NF_ACCEPT;
		skb_push(skb, ETH_HLEN);
		zx279131_idm_xmit(o->eth, skb, e->wifi_chan, 0);
		return NF_STOLEN;
	}
	return NF_ACCEPT;
}

static void zx_idm_hook_add(struct zx_pp_offload *o, struct net_device *dev)
{
	struct nf_hook_ops *hook = &o->wifi_hooks[zx_idm_slot(dev) >> 3];

	if (hook->dev)
		return;
	hook->dev = dev;
	hook->priv = o;
	hook->hook = zx_idm_ingress;
	hook->pf = NFPROTO_NETDEV;
	hook->hooknum = NF_NETDEV_INGRESS;
	hook->priority = -300;
	if (nf_register_net_hook(&init_net, hook))
		hook->dev = NULL;
}

static void zx_idm_hook_del(struct zx_pp_offload *o, struct net_device *dev)
{
	int i;

	for (i = 0; i < ARRAY_SIZE(o->wifi_hooks); i++) {
		struct nf_hook_ops *hook = &o->wifi_hooks[i];

		if (!hook->dev || (dev && hook->dev != dev))
			continue;
		nf_unregister_net_hook(&init_net, hook);
		synchronize_net();
		hook->dev = NULL;
	}
}
