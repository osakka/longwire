/* SPDX-License-Identifier: GPL-3.0-or-later
 * The node's side of M1: numbers, HELLO, candidates, pins, calls, punching.
 * See docs/SWITCHBOARD.md and docs/PROTOCOL.md §4. Policy (who may call me,
 * pick up or not) is the node script's; this is mechanism, plus the pin store,
 * which stays in C because it is a security check. */
#define _GNU_SOURCE
#include <arpa/inet.h>
#include <dirent.h>
#include <errno.h>
#include <pthread.h>
#include <signal.h>
#include <stdint.h>
#include <sys/socket.h>
#include <fcntl.h>
#include <ifaddrs.h>
#include <net/if.h>
#include <netdb.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include "int.h"

#ifndef LW_VERSION
#define LW_VERSION "dev"
#endif
#include "words.h"

/* ---- numbers: 8 random digits + a Damm check digit ------------------------ */

static const uint8_t DAMM[10][10] = {
	{0,3,1,7,5,9,8,6,4,2}, {7,0,9,2,1,5,4,8,6,3}, {4,2,0,6,8,7,1,3,5,9}, {1,7,5,0,9,8,3,4,2,6},
	{6,1,2,3,0,4,5,9,7,8}, {3,6,7,4,2,0,9,5,8,1}, {5,8,6,9,7,2,0,1,3,4}, {8,9,4,5,3,6,2,0,1,7},
	{9,4,3,8,6,1,7,2,0,5}, {2,5,8,1,4,3,6,7,9,0}
};

int damm_ok(const char *d, int n)
{
	int i, x = 0;

	for (i = 0; i < n; i++) {
		if (d[i] < '0' || d[i] > '9')
			return 0;
		x = DAMM[x][d[i] - '0'];
	}
	return x == 0;
}

void mint_number(char out[NUMLEN + 1])
{
	int i, x = 0;
	uint8_t b;

	for (i = 0; i < NUMLEN - 1; i++) {
		do
			lw_rand(&b, 1);
		while (b >= 250);
		out[i] = (char)('0' + b % 10);
		if (i == 0 && out[0] == '0')
			out[0] = '1' + (char)(b % 9);
		x = DAMM[x][out[i] - '0'];
	}
	out[NUMLEN - 1] = (char)('0' + x);	/* DAMM[x][x] == 0, so the whole number checks to 0 */
	out[NUMLEN] = 0;
}

void fmt_number(char out[16], const char *n9)
{
	snprintf(out, 16, "%.3s-%.3s-%.3s", n9, n9 + 3, n9 + 6);
}

/* A number that arrives on the wire is nine digits. Anything else was not given out by a switchboard, and a byte that is
 * not a digit must not reach a pin file, an event or a status line (the checksum is not checked: it never mattered here). */
int num_wire_ok(const uint8_t *s)
{
	int i;

	for (i = 0; i < NUMLEN; i++)
		if (s[i] < '0' || s[i] > '9')
			return 0;
	return 1;
}

int parse_number(const char *in, char out[NUMLEN + 1])
{
	int n = 0;

	for (; *in; in++) {
		if (*in == '-' || *in == ' ')
			continue;
		if (*in < '0' || *in > '9' || n >= NUMLEN)
			return -1;
		out[n++] = *in;
	}
	out[n] = 0;
	return n == NUMLEN && damm_ok(out, NUMLEN) ? 0 : -1;
}

/* ---- full numbers: a switchboard's code, then a local number (ADR 0024) ----------------- */

void home_kid(const lw_node *n, uint8_t out[32])
{
	const char *slash = n->cfg.switchboard[0] ? strrchr(n->cfg.switchboard, '/') : 0;

	memset(out, 0, 32);
	if (slash)
		lw_address_parse(slash + 1, out);
}

void sb_code(const uint8_t kid[32], char out[9])
{
	uint8_t h[32];
	uint32_t v;

	lw_h2(h, "sbcode--", 8, kid, 32);
	v = (uint32_t)h[0] | (uint32_t)h[1] << 8 | (uint32_t)h[2] << 16 | (uint32_t)h[3] << 24;
	snprintf(out, 8, "0%06u", v % 1000000u);	/* a leading 0 is a derived code: no assigned code ever begins with 0 */
}

void full_number(const lw_node *n, const char *local, char *out, size_t cap)
{
	uint8_t k[32];
	char code[9], f[16];

	home_kid(n, k);
	fmt_number(f, local);
	if (n->cfg.switchboard[0]) {
		if (n->home_code[0])			/* the registry's short code is the one to show */
			snprintf(code, sizeof code, "%s", n->home_code);
		else
			sb_code(k, code);
		snprintf(out, cap, "+%s %s", code, f);
	} else
		snprintf(out, cap, "%s", f);
}

/* A number as a person types it: the local part alone (our own switchboard's), or "+CODE local". Codes form a
 * prefix-free plan (ADR 0024), so the separator is optional: our own code is matched as a prefix of the digits. */
int parse_full(const lw_node *n, const char *in, char out[NUMLEN + 1], char *err, size_t errn)
{
	while (*in == ' ')
		in++;
	if (*in == '+') {
		char mine[9], d[24];
		uint8_t k[32];
		size_t l = 0, ml;

		for (in++; *in && l < sizeof d - 1; in++)
			if (*in >= '0' && *in <= '9')
				d[l++] = *in;
			else if (*in != ' ' && *in != '-') {
				snprintf(err, errn, "not a valid number: a full number is + code, then 9 digits");
				return -1;
			}
		d[l] = 0;
		home_kid(n, k);
		sb_code(k, mine);
		ml = strlen(mine);
		if (n->home_code[0] && l >= strlen(n->home_code) && !strncmp(d, n->home_code, strlen(n->home_code)))
			ml = strlen(n->home_code);		/* our assigned code: it cannot also start with 0, so it is not the derived one */
		else if (l >= ml && !strncmp(d, mine, ml))
			;
		else
			ml = 0;
		if (!n->cfg.switchboard[0] || !ml) {
			snprintf(err, errn, "that number is on another switchboard, or its code is mistyped (yours is +%s); calling across switchboards is planned (M9)", mine);
			return -1;
		}
		if (parse_number(d + ml, out)) {
			snprintf(err, errn, "not a valid number (9 digits with a check digit)");
			return -1;
		}
		return 0;
	}
	if (parse_number(in, out)) {
		snprintf(err, errn, "not a valid number (9 digits with a check digit)");
		return -1;
	}
	return 0;
}


/* ---- the committed safety phrase (docs/adr/0040, 0057) ------------------------------------------------------------
 * Inside the session, once it is up: the committing end (the lower key id; "caller" below) commits to a random nonce, the other ("callee") adds
 * its own, the first reveals, and both
 * derive eight words from the two nonces, the two key ids and a value only the two ends of this session share. A node in the middle holds two
 * sessions and had to commit before it knew the other nonce: there is nothing to search offline. */

static void sas_commit(uint8_t out[32], const uint8_t na[16], const uint8_t caller_kid[32])
{
	uint8_t b[16 + 32];

	memcpy(b, na, 16);
	memcpy(b + 16, caller_kid, 32);
	lw_h2(out, "lw-sas-commit", 13, b, sizeof b);
}

/* What both ends of a session know and nobody else does: its two keys, in an order both ends agree on. */
static void sas_bind_of(uint8_t out[32], const lw_sess *s)
{
	uint8_t b[64];
	int lo = memcmp(s->k_send, s->k_recv, 32) < 0;

	memcpy(b, lo ? s->k_send : s->k_recv, 32);
	memcpy(b + 32, lo ? s->k_recv : s->k_send, 32);
	lw_h2(out, "lw-sas-bind", 11, b, sizeof b);
	crypto_wipe(b, sizeof b);
}

static void sas_words(lw_sas *s, const uint8_t caller_kid[32], const uint8_t callee_kid[32])
{
	uint8_t b[16 + 16 + 32 + 32 + 32], h[32];
	int i, o = 0;

	memcpy(b, s->na, 16);
	memcpy(b + 16, s->nb, 16);
	memcpy(b + 32, caller_kid, 32);
	memcpy(b + 64, callee_kid, 32);
	memcpy(b + 96, s->bind, 32);
	lw_h2(h, "lw-sas", 6, b, sizeof b);
	s->words[0] = 0;
	for (i = 0; i < 8; i++)
		o += snprintf(s->words + o, sizeof s->words - (size_t)o, "%s%s", i ? " " : "", LW_WORDS[h[i]]);
	s->state = 1;
}

void addr_str(const struct sockaddr_storage *ss, char *out, size_t n)
{
	char h[INET6_ADDRSTRLEN];

	if (ss->ss_family == AF_INET) {
		const struct sockaddr_in *a = (const void *)ss;

		inet_ntop(AF_INET, &a->sin_addr, h, sizeof h);
		snprintf(out, n, "%s:%u", h, (unsigned)ntohs(a->sin_port));
	} else if (ss->ss_family == AF_INET6) {
		const struct sockaddr_in6 *a = (const void *)ss;

		inet_ntop(AF_INET6, &a->sin6_addr, h, sizeof h);
		snprintf(out, n, "[%s]:%u", h, (unsigned)ntohs(a->sin6_port));
	} else
		snprintf(out, n, "-");
}

/* Whoever is "one source" for a limit: an IPv4 address, or an IPv6 /64 (a host can have as many addresses in its /64 as it likes). */
void net_str(const struct sockaddr_storage *ss, char *out, size_t n)
{
	if (ss->ss_family == AF_INET) {
		char h[INET_ADDRSTRLEN];

		inet_ntop(AF_INET, &((const struct sockaddr_in *)(const void *)ss)->sin_addr, h, sizeof h);
		snprintf(out, n, "%s", h);
	} else if (ss->ss_family == AF_INET6) {
		const uint8_t *a = (const uint8_t *)&((const struct sockaddr_in6 *)(const void *)ss)->sin6_addr;

		snprintf(out, n, "v6:%02x%02x%02x%02x%02x%02x%02x%02x", a[0], a[1], a[2], a[3], a[4], a[5], a[6], a[7]);
	} else
		snprintf(out, n, "-");
}

/* HOST:PORT or [IPV6]:PORT. A name with both kinds of address resolves to the IPv4 one. */
int lw_resolve(const char *hp, struct sockaddr_storage *ss, socklen_t *sl)
{
	char host[96];
	const char *c = strrchr(hp, ':');
	struct addrinfo hint, *res, *r, *pick = 0;
	size_t hl;

	if (!c || c == hp)
		return -1;
	hp += hp[0] == '[';
	hl = (size_t)(c - hp) - (c[-1] == ']');
	if (hl >= sizeof host)
		return -1;
	snprintf(host, sizeof host, "%.*s", (int)hl, hp);
	memset(&hint, 0, sizeof hint);
	hint.ai_family = AF_UNSPEC;
	hint.ai_socktype = SOCK_DGRAM;
	if (getaddrinfo(host, c + 1, &hint, &res))
		return -1;
	for (r = res; r; r = r->ai_next)
		if (r->ai_family == AF_INET || (r->ai_family == AF_INET6 && !pick))
			if (!pick || pick->ai_family != AF_INET)
				pick = r;
	if (!pick) {
		freeaddrinfo(res);
		return -1;
	}
	memcpy(ss, pick->ai_addr, pick->ai_addrlen);
	*sl = pick->ai_addrlen;
	freeaddrinfo(res);
	return 0;
}

void cand_sa(const lw_cand *c, struct sockaddr_storage *ss, socklen_t *sl)
{
	memset(ss, 0, sizeof *ss);
	if (c->fam == 6) {
		struct sockaddr_in6 *a = (void *)ss;

		a->sin6_family = AF_INET6;
		memcpy(&a->sin6_addr, c->ip, 16);
		a->sin6_port = htons(c->port);
		*sl = sizeof *a;
	} else {
		struct sockaddr_in *a = (void *)ss;

		a->sin_family = AF_INET;
		memcpy(&a->sin_addr, c->ip, 4);
		a->sin_port = htons(c->port);
		*sl = sizeof *a;
	}
}

/* The address a socket address names, as a candidate (its type is the caller's to set). */
void sa_cand(const struct sockaddr *sa, lw_cand *c)
{
	memset(c, 0, sizeof *c);
	if (sa->sa_family == AF_INET6) {
		const struct sockaddr_in6 *a = (const void *)sa;

		c->fam = 6;
		memcpy(c->ip, &a->sin6_addr, 16);
		c->port = ntohs(a->sin6_port);
	} else {
		const struct sockaddr_in *a = (const void *)sa;

		c->fam = 4;
		memcpy(c->ip, &a->sin_addr, 4);
		c->port = ntohs(a->sin_port);
	}
}

/* ---- candidates: where the other side may reach us --------------------------- */

static int is_jack(const lw_node *n)
{
	return !strcmp(n->cfg.port_kind, "jack");
}

static int gather(lw_node *n, lw_cand *out, int max)
{
	struct ifaddrs *ifa, *i;
	int c = 0;

	if (max > MAXCANDS - 1)			/* the switchboard adds the address it sees us at */
		max = MAXCANDS - 1;
	if (getifaddrs(&ifa))
		return 0;
	for (i = ifa; i && c < max - 1; i = i->ifa_next) {
		const struct sockaddr_in *a;
		const uint8_t *ip;

		if (is_jack(n) && !strcmp(i->ifa_name, n->cfg.port_arg))	/* an address on our own jack is on the far side of the tunnel: no use to the other end */
			continue;
		if (i->ifa_addr && i->ifa_addr->sa_family == AF_INET6 && (i->ifa_flags & IFF_UP) && n->udp6 >= 0) {
			const struct sockaddr_in6 *a6 = (const void *)i->ifa_addr;

			if (IN6_IS_ADDR_LINKLOCAL(&a6->sin6_addr) || IN6_IS_ADDR_MULTICAST(&a6->sin6_addr) ||
			    ((i->ifa_flags & IFF_LOOPBACK) && !n->cfg.cand_loopback) || leaf_owns(n, 6, (const uint8_t *)&a6->sin6_addr))
				continue;
			memset(&out[c], 0, sizeof out[c]);
			memcpy(out[c].ip, &a6->sin6_addr, 16);
			out[c].port = n->udp6_port;
			out[c].type = CAND_HOST;
			out[c].fam = 6;
			c++;
			continue;
		}
		if (!i->ifa_addr || i->ifa_addr->sa_family != AF_INET || !(i->ifa_flags & IFF_UP) || n->udp < 0)
			continue;
		if ((i->ifa_flags & IFF_LOOPBACK) && !n->cfg.cand_loopback)
			continue;
		a = (const void *)i->ifa_addr;
		ip = (const uint8_t *)&a->sin_addr;
		if ((ip[0] == 169 && ip[1] == 254) || leaf_owns(n, 4, ip))
			continue;
		memset(&out[c], 0, sizeof out[c]);
		memcpy(out[c].ip, ip, 4);
		out[c].port = n->udp_port;
		out[c].type = CAND_HOST;
		out[c].fam = 4;
		c++;
	}
	freeifaddrs(ifa);
	if (n->have_refl && c < max)
		out[c++] = n->refl;
	if (n->pmp.port && n->pmp.have_ip && c < max) {
		memset(&out[c], 0, sizeof out[c]);
		memcpy(out[c].ip, n->pmp.ip, 4);
		out[c].port = n->pmp.port;
		out[c].type = CAND_MAPPED;
		out[c].fam = 4;
		c++;
	}
	return c;
}

static int cands_put(lw_node *n, uint8_t *p, const lw_cand *c, int nc)
{
	int i, o = 1;

	p[0] = (uint8_t)nc | (n->nat == 2 ? CANDS_STRICT : 0);	/* the other end decides who sprays and who probes */
	for (i = 0; i < nc; i++)
		o += cand_put(p + o, &c[i]);
	return o;
}

/* returns bytes consumed, or -1; entries of a kind we do not know are skipped */
static int cands_get(lw_node *n, const uint8_t *p, size_t len, lw_cand *c, int *nc, int *strict)
{
	int i, k, o = 1, w, known;

	if (len < 1)
		return -1;
	k = p[0] & ~CANDS_STRICT;
	if (strict)
		*strict = p[0] & CANDS_STRICT ? 1 : 0;
	if (k > MAXCANDS)
		return -1;
	jnets_fresh(n);
	*nc = 0;
	for (i = 0; i < k; i++) {
		if ((w = cand_get(p + o, len - o, &c[*nc], &known)) < 0)
			return -1;
		o += w;
		if (known && jack_net_has(n, c[*nc].fam, c[*nc].ip) && !(c[*nc].fam == 4 && under_fd(n) >= 0)) {
			char ab[64] = "";

			n->cand_skipped++;
			if (c[*nc].fam == 4)
				snprintf(ab, sizeof ab, "%u.%u.%u.%u", c[*nc].ip[0], c[*nc].ip[1], c[*nc].ip[2], c[*nc].ip[3]);
			else
				inet_ntop(AF_INET6, c[*nc].ip, ab, sizeof ab);
			if (n->now - n->cand_skip_said > 60.0) {		/* said now and then, not for every ring */
				n->cand_skip_said = n->now;
				ev_emit(n, "{\"event\":\"address-skipped\",\"address\":\"%s\",\"port\":%u}", ab, c[*nc].port);
			}
			continue;
		}
		*nc += known;
	}
	return o;
}

/* ---- HELLO: fetch a bundle when only a key id is known ----------------------- */

void hello_request(lw_node *n, lw_peer *p)
{
	uint8_t b[2 + LW_BUNDLE];			/* as long as the answer: a request sent from a forged source address makes no one send more than was sent to them */

	memset(b, 0, sizeof b);
	b[0] = T_HELLO;
	b[1] = 0;
	memcpy(b + 2, p->key_id, 8);
	n->tx_pkts++, n->tx_bytes_all += sizeof b;
	sendto(peer_fd(n, p), b, sizeof b, 0, (struct sockaddr *)&p->ep, p->eplen);
}

void hello_offer(lw_node *n, const struct sockaddr *dst, socklen_t dl)
{
	uint8_t b[2 + LW_BUNDLE];

	b[0] = T_HELLO;
	b[1] = 2;
	memcpy(b + 2, n->id.bundle, LW_BUNDLE);
	usend(n, ufd(n, dst->sa_family), b, sizeof b, dst, dl);
}

unsigned offer_home(const lw_node *n, const uint8_t kid[32])
{
	uint8_t hv[8];

	crypto_blake2b_keyed(hv, 8, (const uint8_t *)&n->hsalt, 8, kid, 32);	/* a key id can be ground to any value: the place is not the key id's to choose */
	return (unsigned)(get32(hv) % OFFERS);
}

void hello_input(lw_node *n, const uint8_t *pkt, size_t len, const struct sockaddr *src, socklen_t sl)
{
	uint8_t kid[32];
	int i;

	if (len < 2)
		return;
	if (pkt[1] == 0 && len == 2 + LW_BUNDLE) {	/* somebody wants our bundle (a request is as long as the answer: nothing is amplified) */
		uint8_t b[2 + LW_BUNDLE];

		n->hello_tokens += (n->now - n->hello_t) * 20.0;	/* 20/s, burst 20, for everyone */
		if (n->hello_tokens > 20.0)
			n->hello_tokens = 20.0;
		n->hello_t = n->now;
		if (n->hello_tokens < 1.0 || memcmp(pkt + 2, n->id.key_id, 8))
			return;
		{						/* 2/s, burst 4, for each source: one host cannot use up everyone's share */
			int k, free_k = 0;

			for (k = 0; k < 16; k++) {
				if (n->hello_src[k].l == sl && !memcmp(&n->hello_src[k].a, src, sl))
					break;
				if (n->hello_src[k].t < n->hello_src[free_k].t)
					free_k = k;
			}
			if (k == 16) {			/* new asker: take the stalest slot */
				k = free_k;
				memset(&n->hello_src[k], 0, sizeof n->hello_src[k]);
				memcpy(&n->hello_src[k].a, src, sl);
				n->hello_src[k].l = sl;
				n->hello_src[k].tok = 4.0;
			} else {
				n->hello_src[k].tok += (n->now - n->hello_src[k].t) * 2.0;
				if (n->hello_src[k].tok > 4.0)
					n->hello_src[k].tok = 4.0;
			}
			n->hello_src[k].t = n->now;
			if (n->hello_src[k].tok < 1.0)
				return;
			n->hello_src[k].tok -= 1.0;
		}
		n->hello_tokens -= 1.0;
		b[0] = T_HELLO;
		b[1] = 1;
		memcpy(b + 2, n->id.bundle, LW_BUNDLE);
		sendto(n->rx_fd, b, sizeof b, 0, src, sl);
	} else if (pkt[1] == 1 && len == 2 + LW_BUNDLE && pkt[2] == 0x01) {	/* a bundle: believe it only if it hashes to the key id we hold */
		lw_h(kid, pkt + 2, LW_BUNDLE);
		for (i = 0; i < n->maxpeers; i++) {
			lw_peer *p = &n->peers[i];

			if (p->used && !p->have_bundle && !crypto_verify32(p->key_id, kid)) {
				memcpy(p->bundle, pkt + 2, LW_BUNDLE);
				p->have_bundle = 1;
				return;
			}
		}
	} else if (pkt[1] == 2 && len == 2 + LW_BUNDLE && pkt[2] == 0x01 && n->role) {	/* an introduction */
		lw_offer *a, *b2, *o;

		lw_h(kid, pkt + 2, LW_BUNDLE);
		a = &n->offers[offer_home(n, kid)];
		b2 = &n->offers[offer_home(n, kid) ^ 1];
		if (a->used && !crypto_verify32(a->key_id, kid))
			o = a;
		else if (b2->used && !crypto_verify32(b2->key_id, kid))
			o = b2;
		else if (!a->used)
			o = a;
		else if (!b2->used)
			o = b2;
		else
			o = a->t <= b2->t ? a : b2;
		memcpy(o->bundle, pkt + 2, LW_BUNDLE);
		memcpy(o->key_id, kid, 32);
		o->t = n->now;
		o->used = 1;
	}
}

/* ---- pins: a number is bound to the first key that answered to it ------------- */

static void pins_load(lw_node *n)
{
	char path[300], line[160];
	FILE *f;

	snprintf(path, sizeof path, "%s/known", n->cfg.state_dir);
	if (!(f = fopen(path, "r")))
		return;
	while (fgets(line, sizeof line, f)) {
		char t1[80], t2[80], t3[80], *num, *hex;
		int got;
		pin p;

		memset(&p, 0, sizeof p);
		got = sscanf(line, "%79s %79s %79s", t1, t2, t3);
		if (got == 3) {						/* switchboard key id, number, key id */
			if (lw_address_parse(t1, p.sb))
				continue;
			num = t2;
			hex = t3;
		} else if (got == 2) {					/* the first format: no switchboard named */
			home_kid(n, p.sb);
			num = t1;
			hex = t2;
		} else
			continue;
		if (strlen(num) != NUMLEN || lw_address_parse(hex, p.key_id))
			continue;
		memcpy(p.number, num, NUMLEN + 1);
		if (n->npins == n->cappins) {
			n->cappins = n->cappins ? n->cappins * 2 : 16;
			n->pins = realloc(n->pins, (size_t)n->cappins * sizeof *n->pins);
		}
		n->pins[n->npins++] = p;
	}
	fclose(f);
}

/* Is pin i for a number on our own switchboard? (Pins for other switchboards wait for federation.) */
static int pin_home(const lw_node *n, int i)
{
	uint8_t h[32];

	home_kid(n, h);
	return !memcmp(n->pins[i].sb, h, 32);
}

int pin_check(lw_node *n, const char *num, const uint8_t kid[32])
{
	int i;

	for (i = 0; i < n->npins; i++)
		if (pin_home(n, i) && !strcmp(n->pins[i].number, num))
			return crypto_verify32(n->pins[i].key_id, kid) ? -1 : 1;
	return 0;
}

static void pin_add(lw_node *n, const char *num, const uint8_t kid[32])
{
	char path[300], hex[65];
	FILE *f;

	if (pin_check(n, num, kid))
		return;
	if (n->npins == n->cappins) {
		n->cappins = n->cappins ? n->cappins * 2 : 16;
		n->pins = realloc(n->pins, (size_t)n->cappins * sizeof *n->pins);
	}
	memcpy(n->pins[n->npins].number, num, NUMLEN + 1);
	memcpy(n->pins[n->npins].key_id, kid, 32);
	home_kid(n, n->pins[n->npins].sb);
	n->npins++;
	snprintf(path, sizeof path, "%s/known", n->cfg.state_dir);
	lw_hex(hex, kid, 32);
	if ((f = fopen(path, "a"))) {
		char sbh[65];

		lw_hex(sbh, n->pins[n->npins - 1].sb, 32);
		chmod(path, 0600);
		fprintf(f, "%s %s %s\n", sbh, num, hex);
		fclose(f);
	}
}

static int pin_remove(lw_node *n, const char *num)
{
	char path[300], tmp[310], hex[65];
	FILE *f;
	int i, j, found = 0;

	for (i = j = 0; i < n->npins; i++) {
		if (pin_home(n, i) && !strcmp(n->pins[i].number, num)) {
			found = 1;
			continue;
		}
		n->pins[j++] = n->pins[i];
	}
	n->npins = j;
	if (!found)
		return 0;
	snprintf(path, sizeof path, "%s/known", n->cfg.state_dir);
	snprintf(tmp, sizeof tmp, "%s.new", path);		/* written whole, then put in place: a crash keeps the old pins */
	if ((f = fopen(tmp, "w"))) {
		chmod(tmp, 0600);
		for (i = 0; i < n->npins; i++) {
			char sbh[65];

			lw_hex(hex, n->pins[i].key_id, 32);
			lw_hex(sbh, n->pins[i].sb, 32);
			fprintf(f, "%s %s %s\n", sbh, n->pins[i].number, hex);
		}
		if (fclose(f) == 0)
			rename(tmp, path);
		else
			unlink(tmp);
	}
	return 1;
}

/* A switchboard's name, looked up again every 2 s for up to 30 s while it does not resolve: a node started with its machine (a service at boot, a
 * container) can come up before the name servers do, and it waits for them instead of ending (ADR 0116). 0 when resolved. */
static int resolve_wait(const char *hp, struct sockaddr_storage *ss, socklen_t *len)
{
	double t0 = lw_now();

	while (lw_resolve(hp, ss, len)) {
		struct timespec ts = { 2, 0 };

		if (lw_now() - t0 >= 30.0)
			return -1;
		nanosleep(&ts, 0);
	}
	return 0;
}

/* ---- the switchboard's name, looked up again (docs/adr/0117) ----------------------------------------------------------------------------------
 * A node looks its switchboard's name up as it starts. A name server that answers wrongly then (a broken chain during an outage answered 10.0.0.1 for
 * a public name) would have the node dial that address for good. So while the switchboard is silent the name is looked up again, every 30 s, and a
 * different answer moves the node there at once. A failed lookup keeps the address it has. The worker cannot look names up itself: its sandbox
 * (docs/adr/0062) allows no new socket to a name service's local daemon and loads no library, and a lookup can block for seconds, which the loop
 * must not. So a small process does it, made before any key is loaded: it holds no key and no capability, and ends when the node does. In an app
 * (an embedded node: no sandbox, and no process of its own) it is a thread. One question at a time over a socket pair: HOST:PORT out, the answer back. */
struct rsv_answer {
	int rc;
	socklen_t len;
	struct sockaddr_storage ss;
};

static void rsv_loop(int fd)
{
	char hp[200];
	struct rsv_answer a;
	ssize_t r;

	while ((r = recv(fd, hp, sizeof hp - 1, 0)) > 0) {
		hp[r] = 0;
		memset(&a, 0, sizeof a);
		a.len = sizeof a.ss;
		a.rc = lw_resolve(hp, &a.ss, &a.len);
		if (send(fd, &a, sizeof a, MSG_NOSIGNAL) != (ssize_t)sizeof a)
			break;
	}
}

int lw_resolver_start(void)
{
	int sv[2];
	pid_t pid;

	if (socketpair(AF_UNIX, SOCK_SEQPACKET | SOCK_CLOEXEC, 0, sv))
		return -1;
	fflush(0);
	if ((pid = fork()) < 0) {
		close(sv[0]);
		close(sv[1]);
		return -1;
	}
	if (pid == 0) {
		DIR *d;
		struct dirent *e;
		int fd, keep = sv[1];

		signal(SIGTERM, SIG_DFL);
		signal(SIGINT, SIG_DFL);
		signal(SIGPIPE, SIG_IGN);
		if (lw_caps_drop())
			_exit(1);
		if ((fd = open("/dev/null", O_RDWR)) >= 0) {	/* not the starter's output either: whoever reads that (a test, a pipe) waits for it to close */
			dup2(fd, 0);
			dup2(fd, 1);
			dup2(fd, 2);
			if (fd > 2)
				close(fd);
		}
		setsid();				/* nor its terminal's signals */
		if ((d = opendir("/proc/self/fd"))) {	/* nothing of the starter's but the one socket */
			while ((e = readdir(d)))
				if ((fd = atoi(e->d_name)) > 2 && fd != keep && fd != dirfd(d))
					close(fd);
			closedir(d);
		}
		rsv_loop(keep);
		_exit(0);
	}
	close(sv[1]);
	return sv[0];
}

void lw_node_resolver(lw_node *n, int fd)
{
	n->rsv_fd = fd;
}

static void *rsv_thread(void *a)
{
	int fd = (int)(intptr_t)a;

	rsv_loop(fd);
	close(fd);
	return 0;
}

/* An embedded node's looker-up: a thread for one lookup, made when one is wanted and ended when its answer is in (the node closes its end), so a
 * running node that needs none holds no thread and no descriptor for it. */
void rsv_thread_start(lw_node *n)
{
	int sv[2];
	pthread_t t;

	if (n->rsv_fd >= 0 || socketpair(AF_UNIX, SOCK_SEQPACKET | SOCK_CLOEXEC, 0, sv))
		return;
	if (pthread_create(&t, 0, rsv_thread, (void *)(intptr_t)sv[1])) {
		close(sv[0]);
		close(sv[1]);
		return;
	}
	pthread_detach(t);
	n->rsv_fd = sv[0];
}

static void sb_resolve_timers(lw_node *n)
{
	lw_peer *p;
	struct rsv_answer a;

	if (n->sb < 0 || !n->sb_hp[0] || (n->rsv_fd < 0 && !n->cfg.embedded))
		return;
	p = &n->peers[n->sb];
	if (n->rsv_busy) {
		ssize_t r = recv(n->rsv_fd, &a, sizeof a, MSG_DONTWAIT);

		if (r == 0 || (r < 0 && errno != EAGAIN && errno != EWOULDBLOCK)) {	/* the looker-up is gone: the node goes on with what it has */
			close(n->rsv_fd);
			n->rsv_fd = -1;
			return;
		}
		if (r != (ssize_t)sizeof a)
			return;
		n->rsv_busy = 0;
		if (n->cfg.embedded) {			/* its thread ends with this */
			close(n->rsv_fd);
			n->rsv_fd = -1;
		}
		if (!a.rc && !p->cur.valid && (a.len != p->eplen || memcmp(&a.ss, &p->ep, a.len))) {
			char was[64], now[64];

			addr_str(&p->ep, was, sizeof was);
			memcpy(&p->ep, &a.ss, sizeof p->ep);
			p->eplen = a.len;
			addr_str(&p->ep, now, sizeof now);
			p->hs.tries = 0;			/* dialled at once, not after the back-off the old address earned */
			p->hs.next_retry = n->now;
			p->last_hs_try = 0;
			n->sb_quiet = 0;			/* and said again if the new one is silent too (sb_quiet_timers) */
			n->sb_probe = 0;
			n->sb_big = 0;
			n->sb_quiet_host = 0;
			ev_emit(n, "{\"event\":\"switchboard-moved\",\"from\":\"%s\",\"to\":\"%s\"}", was, now);
		}
	}
	if (p->cur.valid) {
		n->sb_lost = 0;
		return;
	}
	if (!n->sb_lost) {
		n->sb_lost = n->now;
		n->sb_rr_next = n->now + 15.0;		/* a switchboard that is only slow to answer is not looked up again */
	}
	if (!n->rsv_busy && n->now >= n->sb_rr_next) {
		if (n->rsv_fd < 0)
			rsv_thread_start(n);
		if (n->rsv_fd >= 0 && send(n->rsv_fd, n->sb_hp, strlen(n->sb_hp), MSG_DONTWAIT | MSG_NOSIGNAL) == (ssize_t)strlen(n->sb_hp))
			n->rsv_busy = 1;
		n->sb_rr_next = n->now + 30.0;
	}
}

/* The road changed: the switchboard's name is looked up again with the next look, not 30 s on. */
void sb_resolve_soon(lw_node *n)
{
	if (n->sb_lost)
		n->sb_rr_next = n->now;
}

/* Register with a switchboard given as HOST:PORT/KEY (for a switchboard worker: the registry of codes). */
/* A node's switchboard is looked up before the jack is attached: once a node holds a jack that takes everything (docs/adr/0045, 0056), every
 * packet of the machine goes into the line, name lookups too, and there is no way out through it until a call is up. */
int sb_lookup(lw_node *n, char *err, size_t errn)
{
	char hp[200];
	const char *spec = n->cfg.switchboard, *slash = strrchr(spec, '/');

	if (n->role || !spec[0] || !slash || (size_t)(slash - spec) >= sizeof hp)
		return 0;			/* nothing to look up, or sb_connect says what is wrong with it */
	snprintf(hp, sizeof hp, "%.*s", (int)(slash - spec), spec);
	if (resolve_wait(hp, &n->sb_pre, &n->sb_pre_len)) {
		n->sb_pre_len = 0;
		snprintf(err, errn, "cannot resolve %s (tried for 30 s)", hp);
		return -1;
	}
	return 0;
}

int sb_connect(lw_node *n, const char *spec, char *err, size_t errn)
{
	char hp[200];
	const char *slash = strrchr(spec, '/');
	uint8_t kid[32];
	lw_peer *p;

	if (!slash || (size_t)(slash - spec) >= sizeof hp) {
		snprintf(err, errn, "%s wants HOST:PORT/KEYID (64 hex or lw1...)", n->role ? "--registry" : "--switchboard");
		return -1;
	}
	snprintf(hp, sizeof hp, "%.*s", (int)(slash - spec), spec);
	if (lw_address_parse(slash + 1, kid)) {
		snprintf(err, errn, "bad switchboard key id '%s'", slash + 1);
		return -1;
	}
	if (!(p = peer_add_keyid(n, kid))) {
		snprintf(err, errn, "peer table full");
		return -1;
	}
	if (n->sb_pre_len && !n->role) {		/* looked up before the jack was attached (sb_lookup) */
		memcpy(&p->ep, &n->sb_pre, sizeof p->ep);
		p->eplen = n->sb_pre_len;
	} else if (resolve_wait(hp, &p->ep, &p->eplen)) {
		snprintf(err, errn, "cannot resolve %s (tried for 30 s)", hp);
		return -1;
	}
	p->dial = 1;
	p->is_sb = 1;
	n->sb = (int)(p - n->peers);
	snprintf(n->sb_hp, sizeof n->sb_hp, "%s", hp);
	return 0;
}

/* ---- setup ------------------------------------------------------------------- */

int node_init(lw_node *n, char *err, size_t errn)
{
	if (n->cfg.name[0] && !name_ok((const uint8_t *)n->cfg.name, strlen(n->cfg.name))) {
		snprintf(err, errn, "--name must be at most %d bytes of text with no control characters", LW_NAME_MAX);
		return -1;
	}
	n->sb = -1;
	n->rsv_fd = -1;
	n->exit_pi = -1;
	n->ncalls = n->maxpeers;
	n->calls = calloc((size_t)n->ncalls, sizeof *n->calls);
	if (!n->calls) {
		snprintf(err, errn, "out of memory");
		return -1;
	}
	line_init(n);
	pins_load(n);
	if (n->cfg.switchboard[0] && sb_connect(n, n->cfg.switchboard, err, errn))
		return -1;
	return 0;
}

/* ---- events and calls -------------------------------------------------------- */

static const char *reason_str(int r)
{
	switch (r) {
	case R_UNKNOWN: return "unknown number";
	case R_OFFLINE: return "not online";
	case R_DECLINED: return "declined";
	case R_BUSY: return "busy";
	case R_POLICY: return "refused by the switchboard";
	case R_TIMEOUT: return "no answer";
	case R_SELF: return "that is your own number";
	}
	return "failed";
}

static lw_peer *sbp(lw_node *n)
{
	return n->sb >= 0 && n->peers[n->sb].cur.valid ? &n->peers[n->sb] : 0;
}

/* ---- the call table: a line is many calls at once ------------------------------ */

static lw_call *call_by_id(lw_node *n, const uint8_t id[8])
{
	int i;

	for (i = 0; i < n->ncalls; i++)
		if (n->calls[i].state != CALL_IDLE && !memcmp(n->calls[i].id, id, 8))
			return &n->calls[i];
	return 0;
}

static lw_call *call_out_for(lw_node *n, const char *num)
{
	int i;

	for (i = 0; i < n->ncalls; i++)
		if (n->calls[i].state == CALL_OUT && !strcmp(n->calls[i].number, num))
			return &n->calls[i];
	return 0;
}

static lw_call *call_slot(lw_node *n)
{
	int i;

	for (i = 0; i < n->ncalls; i++)
		if (n->calls[i].state == CALL_IDLE) {
			memset(&n->calls[i], 0, sizeof n->calls[i]);
			n->calls[i].peer = -1;
			return &n->calls[i];
		}
	return 0;
}

int call_for_number(lw_node *n, const char *num)
{
	int i;

	for (i = 0; i < n->ncalls; i++)
		if (n->calls[i].state != CALL_IDLE && !strcmp(n->calls[i].number, num))
			return 1;
	return 0;
}

static void call_end(lw_call *c)
{
	memset(c, 0, sizeof *c);
	c->peer = -1;
}

/* How many calls a person is being asked about or waiting on: an admitted mesh call never counts. */
static int interactive(lw_node *n)
{
	int i, c = 0;

	for (i = 0; i < n->ncalls; i++) {
		const lw_call *k = &n->calls[i];

		if ((k->state == CALL_OUT && !k->auto_) || (k->state == CALL_RINGING && !k->admitted))
			c++;
	}
	return c;
}

static void send_answer(lw_node *n, lw_call *c, int verdict)
{
	lw_peer *s = sbp(n);
	uint8_t b[8 + 1 + 1 + MAXCANDS * CANDWIRE];
	lw_cand cc[MAXCANDS];
	int nc;

	if (!s)
		return;
	memcpy(b, c->id, 8);
	b[8] = (uint8_t)verdict;
	if (verdict == V_ACCEPT)
		c->answered = 1;
	nc = verdict == V_ACCEPT ? gather(n, cc, MAXCANDS) : 0;
	ctl_msg_send(n, s, M_ANSWER, b, 9 + (size_t)cands_put(n, b + 9, cc, nc));
}

/* Start a call: the interactive kind a person asked for, or a mesh call to a fellow member. */
int call_dial(lw_node *n, const char *num, int auto_, char *err, size_t errn)
{
	lw_peer *s = sbp(n);
	uint8_t b[NUMLEN + 1 + MAXCANDS * CANDWIRE + 2 + ADMIT_LEN];
	lw_cand cc[MAXCANDS];
	uint8_t admit[ADMIT_LEN];
	lw_call *c;
	size_t o;
	int nc;

	if (!s || !n->registered) {
		snprintf(err, errn, "no dial tone: not registered with a switchboard");
		return -1;
	}
	if (!strcmp(num, n->number)) {
		snprintf(err, errn, "%s", reason_str(R_SELF));
		return -1;
	}
	if (call_for_number(n, num)) {
		snprintf(err, errn, "already connected to, or calling, that number");
		return -1;
	}
	if (!auto_ && interactive(n)) {
		snprintf(err, errn, "already dialing or ringing: answer or hang up first");
		return -1;
	}
	if (!(c = call_slot(n))) {
		snprintf(err, errn, "too many calls");
		return -1;
	}
	c->state = CALL_OUT;
	c->we_caller = 1;
	if (!auto_)				/* a person asked for this number: the guard lets it speak for the network, whoever places the next call */
		asked_add(n, num);
	c->auto_ = auto_;
	memcpy(c->number, num, NUMLEN + 1);
	c->deadline = n->now + (auto_ ? MESH_RING : 65.0);	/* outlast the callee's 60 s of ringing; a mesh call is answered by the node itself, at once, or not at all */
	c->sb_born = s->cur.born;
	memcpy(b, num, NUMLEN);
	nc = gather(n, cc, MAXCANDS);
	o = NUMLEN + (size_t)cands_put(n, b + NUMLEN, cc, nc);
	if (line_admit_for(n, admit))			/* present our admit: a member we dial will not ask about us */
		o += (size_t)tlv_put(b + o, TAG_ADMIT, admit, ADMIT_LEN);
	ctl_msg_send(n, s, M_DIAL, b, o);
	return 0;
}

void punch_pkt(lw_node *n, const lw_call *c, uint8_t pk[33])
{
	pk[0] = T_PUNCH;
	memcpy(pk + 1, c->id, 8);
	memcpy(pk + 9, n->id.key_id, 8);
	crypto_blake2b_keyed(pk + 17, 16, c->token, 32, pk, 17);
}

static void punch_send(lw_node *n, lw_call *c)
{
	uint8_t pk[33];
	int i;

	punch_pkt(n, c, pk);
	for (i = 0; i < c->npc; i++) {
		struct sockaddr_storage a;
		socklen_t al;

		cand_sa(&c->pc[i], &a, &al);
		usend(n, ufd(n, a.ss_family), pk, sizeof pk, (struct sockaddr *)&a, al);
	}
	if (c->have_verified)		/* answer from where it really came from */
		usend(n, c->peer >= 0 ? peer_fd(n, &n->peers[c->peer]) : ufd(n, c->verified.ss_family), pk, sizeof pk, (struct sockaddr *)&c->verified, c->verified_len);
}

/* ECHO (docs/PROTOCOL.md section 4). A switchboard answers on its second port with the address it sees the asker at; a node
 * compares that with what the first port said. The same port both times means the NAT keeps one mapping however many
 * destinations there are (easy); a different port means it makes a new one for each (strict). */
/* The echo port answers anyone, with no handshake: a budget per source address (burst 8, then 2 a second; a node asks it at most six times when it starts) and
 * one for all (2000, then 1000 a second), so it cannot be used to make the switchboard send without end (docs/adr/0052). Sources are told apart by a keyed hash,
 * like the handshake's (hs.c), so one cannot pick addresses that share a bucket. */
static int echo_ok(lw_node *n, const struct sockaddr_in *a)
{
	uint8_t b[4], hv[8];
	uint64_t id;
	int i;

	n->echo_gtok += (n->now - n->echo_gt) * 1000.0;
	n->echo_gt = n->now;
	if (n->echo_gtok > 2000.0)
		n->echo_gtok = 2000.0;
	if (n->echo_gtok < 1.0)
		return 0;
	memcpy(b, &a->sin_addr, 4);
	crypto_blake2b_keyed(hv, 8, (const uint8_t *)&n->hsalt, 8, b, 4);
	memcpy(&id, hv, 8);
	i = (int)(id % SRC_BUCKETS);
	if (n->echol[i].id != id) {		/* a slot is taken over: the one it held had a full bucket by now, or is a neighbour that shares it */
		if (!n->echol[i].id || n->echol[i].tok + (n->now - n->echol[i].t) * 2.0 >= 8.0) {
			n->echol[i].id = id;
			n->echol[i].tok = 8.0;
			n->echol[i].t = n->now;
		}
	}
	n->echol[i].tok += (n->now - n->echol[i].t) * 2.0;
	n->echol[i].t = n->now;
	if (n->echol[i].tok > 8.0)
		n->echol[i].tok = 8.0;
	if (n->echol[i].tok < 1.0)
		return 0;
	n->echol[i].tok -= 1.0;
	n->echo_gtok -= 1.0;
	return 1;
}

void echo_serve(lw_node *n)
{
	echo_serve_fd(n, n->udp2);
}

/* Answer one ECHO on `fd`: the address and port the asker was seen at, in fewer bytes than it sent, within the echo budget. */
static void echo_reply(lw_node *n, int fd, const uint8_t *in, size_t r, const struct sockaddr_in *a)
{
	uint8_t out[15];

	if (r < 40 || in[0] != T_ECHO || a->sin_family != AF_INET)	/* a request is longer than its reply: no amplification */
		return;
	if (!echo_ok(n, a)) {
		n->echo_shed++;
		return;
	}
	out[0] = T_ECHO;
	memcpy(out + 1, in + 1, 8);
	memcpy(out + 9, &a->sin_addr, 4);
	put16(out + 13, ntohs(a->sin_port));
	n->tx_pkts++, n->tx_bytes_all += sizeof out;
	sendto(fd, out, sizeof out, 0, (const struct sockaddr *)a, sizeof *a);
}

void echo_serve_fd(lw_node *n, int fd)
{
	uint8_t in[64];
	struct sockaddr_in a;
	socklen_t al;
	int i;

	for (i = 0; i < 64; i++) {
		al = sizeof a;
		ssize_t r = recvfrom(fd, in, sizeof in, 0, (struct sockaddr *)&a, &al);

		if (r < 0)
			break;
		if (al == sizeof a)
			echo_reply(n, fd, in, (size_t)r, &a);
	}
}

/* An ECHO to a switchboard's echo port, its port + 2747 (docs/adr/0053). `sw` is the switchboard's own address. */
static void echo_send(lw_node *n, const struct sockaddr_in *sw, const uint8_t *q, size_t len)
{
	struct sockaddr_in a = *sw;
	int p = ntohs(sw->sin_port);

	a.sin_port = htons((uint16_t)echo_port_of(p));
	usend(n, n->udp, q, len, (struct sockaddr *)&a, sizeof a);
}

void echo_input(lw_node *n, const uint8_t *pkt, size_t len, const struct sockaddr *src, socklen_t sl)
{
	lw_peer *s = sbp(n);
	const struct sockaddr_in *a = (const struct sockaddr_in *)src;

	if (n->role) {				/* a switchboard answers an ECHO on its main port too, so that one socket can ask both ports and compare, with no session and no number (`longwire natprobe`, ADR 0115) */
		if (sl == sizeof *a && len < 64)
			echo_reply(n, n->udp, pkt, len, a);
		return;
	}

	if (!s && n->sb >= 0 && n->sb_probe == 1 && len == 15 && !memcmp(pkt + 1, n->sb_probe_nonce, 8) && sl == sizeof *a &&
	    n->peers[n->sb].ep.ss_family == AF_INET && a->sin_addr.s_addr == ((struct sockaddr_in *)&n->peers[n->sb].ep)->sin_addr.s_addr) {
		n->sb_probe = 2;		/* the switchboard's host answers: the path is open both ways (docs/adr/0048) */
		return;
	}
	if (!s && n->sb >= 0 && n->sb_big == 1 && len == 15 && !memcmp(pkt + 1, n->sb_big_nonce, 8) && sl == sizeof *a &&
	    n->peers[n->sb].ep.ss_family == AF_INET && a->sin_addr.s_addr == ((struct sockaddr_in *)&n->peers[n->sb].ep)->sin_addr.s_addr) {
		n->sb_big = 2;			/* and a datagram as large as a handshake's gets there too */
		return;
	}

	if (n->role || len != 15 || !s || !n->have_refl || !n->echo_tries || memcmp(pkt + 1, n->echo_nonce, 8) ||
	    sl != sizeof *a || s->ep.ss_family != AF_INET || a->sin_addr.s_addr != ((struct sockaddr_in *)&s->ep)->sin_addr.s_addr)
		return;
	n->nat = (!memcmp(pkt + 9, n->refl.ip, 4) && get16(pkt + 13) == n->refl.port) ? 1 : 2;
	n->echo_tries = 0;
	n->next_echo = n->now + 600.0;
}

static void echo_ask(lw_node *n, lw_peer *s)
{
	uint8_t q[40] = { T_ECHO };
	struct sockaddr_in a;

	if (s->ep.ss_family != AF_INET || n->udp < 0)
		return;				/* ECHO is IPv4 only */
	lw_rand(n->echo_nonce, 8);
	memcpy(q + 1, n->echo_nonce, 8);
	memcpy(&a, &s->ep, sizeof a);
	echo_send(n, &a, q, sizeof q);	/* not into the jack, if a route sends the switchboard's address there */
	n->echo_tries++;
	n->next_echo = n->now + 2.0;
}

void punch_input(lw_node *n, const uint8_t *pkt, size_t len, const struct sockaddr *src, socklen_t sl)
{
	lw_call *c;
	uint8_t mac[16];
	lw_peer *p;

	if (len != 33 || sl > sizeof c->verified || !(c = call_by_id(n, pkt + 1)) || c->state != CALL_PUNCH || c->peer < 0)
		return;
	crypto_blake2b_keyed(mac, 16, c->token, 32, pkt, 17);
	if (crypto_verify16(mac, pkt + 17))
		return;
	p = &n->peers[c->peer];
	if (memcmp(pkt + 9, p->key_id, 8))		/* must be the other end, not an echo of our own */
		return;
	if (c->have_verified)
		return;
	memcpy(&c->verified, src, sl);
	c->verified_len = sl;
	c->have_verified = 1;
	if (p->relayed) {			/* a try for a better path: the session is up, so just aim some copies at this address */
		memcpy(&p->probe_ep, src, sl);
		p->probe_len = sl;
		p->probe_until = n->now + 10.0;
		p->probe_next = 0;
		punch_send(n, c);
		call_end(c);
		return;
	}
	memcpy(&p->ep, src, sl);
	p->eplen = sl;
	if (n->rx_fd != n->udp && spray_is(n, n->rx_fd))	/* found by a probe on one of the sprayed sockets: keep that one */
		spray_adopt(n, p);
	punch_send(n, c);			/* open the way back at once */
	if (c->we_caller) {			/* the caller makes the handshake */
		p->dial = 1;
		p->last_hs_try = 0;
		c->state = CALL_SETUP;
	}
}

/* End every call on a peer and drop it. */
void call_drop_peer(lw_node *n, lw_peer *p, const char *why)
{
	int i, idx = (int)(p - n->peers);

	(void)why;
	for (i = 0; i < n->ncalls; i++)
		if (n->calls[i].state != CALL_IDLE && n->calls[i].peer == idx)
			call_end(&n->calls[i]);
	peer_drop(n, p);
}

void call_drop_all(lw_node *n, const char *why)
{
	int i;

	for (i = 0; i < n->maxpeers; i++)
		if (n->peers[i].used && !n->peers[i].is_sb)
			call_drop_peer(n, &n->peers[i], why);
	for (i = 0; i < n->ncalls; i++)
		call_end(&n->calls[i]);
}

lw_peer *peer_by_number(lw_node *n, const char *num)
{
	int i;

	for (i = 0; i < n->maxpeers; i++)
		if (n->peers[i].used && !n->peers[i].is_sb && !strcmp(n->peers[i].number, num))
			return &n->peers[i];
	return 0;
}

/* A call is up: the two ends find out whether either holds a line. */
/* The committed safety phrase runs inside the session, a few messages after it comes up (docs/adr/0040, 0057). "caller" is the committing end, the one
 * with the lower key id, whichever end dialled; "callee" is the other:
 *   caller -> callee   0 commit(32)      H(na, caller's key id): bound before the callee has said anything
 *   callee -> caller   1 nb(16)          a nonce the caller could not have chosen
 *   caller -> callee   2 na(16)          the reveal; the callee checks it against the commit
 *   callee -> caller   3                 acknowledged
 * Both then derive eight words from na, nb, the two key ids and the session's own binding. A node that is in the middle of two sessions had to commit
 * before it knew the other nonce, so it has no search to run. An end that keeps talking but does not take part within SAS_WAIT ends the call (docs/adr/0055). */
#define SAS_WAIT 10.0			/* the exchange is retried every second; an end that keeps talking and never takes part in it for this long is not doing it */

/* Whether a person here made or answered a call to this peer: a mesh call to a fellow member, dialled or admitted without anyone, is not. It decides only what
 * the desktop puts in front of the person (docs/adr/0057); the exchange itself is the same for every peer. */
static int peer_mesh(lw_node *n, const lw_peer *p)
{
	int i, idx = (int)(p - n->peers);

	for (i = 0; i < n->ncalls; i++)
		if (n->calls[i].state != CALL_IDLE && n->calls[i].peer == idx && !n->calls[i].auto_)
			return 0;
	return 1;
}

static void sas_ev(lw_node *n, lw_peer *p)
{
	char f[16];

	fmt_number(f, p->number);
	ev_emit(n, "{\"event\":\"sas\",\"number\":\"%s\",\"phrase\":\"%s\",\"mesh\":%s}", f, p->sas.words, peer_mesh(n, p) ? "true" : "false");
}

static void sas_fail(lw_node *n, lw_peer *p, const char *why)
{
	uint8_t lv = 0;
	char f[16];
	int i, idx = (int)(p - n->peers);

	fmt_number(f, p->number);
	ev_emit(n, "{\"event\":\"sas-failed\",\"number\":\"%s\",\"reason\":\"%s\"}", f, why);
	p->sas.state = 2;
	ctl_msg_send(n, p, M_BYE, &lv, 1);
	for (i = 0; i < n->ncalls; i++)
		if (n->calls[i].state != CALL_IDLE && n->calls[i].peer == idx)
			call_end(&n->calls[i]);
	peer_drop(n, p);
}

/* The other end keeps talking but never takes part in the exchange: something on the way strips it, or it is not longwire as we know it. The call ends (docs/adr/0055).
 * Keeps talking means heard from in the second half of the wait: an end that said something just as the session came up and then went silent has gone, and
 * the dead-peer timer says so (call-lost). Until it speaks again it is not judged. */
static void sas_none(lw_node *n, lw_peer *p)
{
	if (p->last_rx <= p->sas.born + SAS_WAIT / 2)
		return;
	sas_fail(n, p, "the other end did not take part in the safety phrase exchange");
}

/* A peer reached through the switchboard has its session: the exchange starts, once for the peer, whatever calls led to it, crossed or not (docs/adr/0057).
 * Which end commits first is decided by the two key ids, which both ends know alike; a call's direction can differ between the ends. */
static void sas_start(lw_node *n, lw_peer *pe)
{
	memset(&pe->sas, 0, sizeof pe->sas);
	pe->sas.mode = 1;
	pe->sas.caller = memcmp(n->id.key_id, pe->key_id, 32) < 0;
	pe->sas.born = n->now;
	sas_bind_of(pe->sas.bind, &pe->cur);
	if (pe->sas.caller) {
		uint8_t m[33];

		lw_rand(pe->sas.na, 16);
		pe->sas.have_na = 1;
		m[0] = 0;
		sas_commit(m + 1, pe->sas.na, n->id.key_id);
		ctl_msg_send(n, pe, M_SAS, m, sizeof m);
		pe->sas.tries = 1;
		pe->sas.next = n->now + 1.0;
	}
}

static void sas_input(lw_node *n, lw_peer *p, const uint8_t *pl, size_t len)
{
	uint8_t m[17];

	if (len < 1 || p->sas.mode != 1)
		return;
	switch (pl[0]) {
	case 0:						/* the commitment (callee) */
		if (len < 33 || p->sas.caller)
			return;
		if (!p->sas.have_c) {
			memcpy(p->sas.c, pl + 1, 32);
			p->sas.have_c = 1;
			lw_rand(p->sas.nb, 16);
			p->sas.have_nb = 1;
		}
		m[0] = 1;				/* said again, so are we: the caller repeats until it hears */
		memcpy(m + 1, p->sas.nb, 16);
		ctl_msg_send(n, p, M_SAS, m, sizeof m);
		break;
	case 1:						/* the callee's nonce (caller) */
		if (len < 17 || !p->sas.caller || p->sas.have_nb || !p->sas.have_na)
			return;
		memcpy(p->sas.nb, pl + 1, 16);
		p->sas.have_nb = 1;
		sas_words(&p->sas, n->id.key_id, p->key_id);
		sas_ev(n, p);
		m[0] = 2;
		memcpy(m + 1, p->sas.na, 16);
		ctl_msg_send(n, p, M_SAS, m, sizeof m);
		p->sas.tries = 1;
		p->sas.next = n->now + 1.0;
		break;
	case 2: {					/* the reveal (callee) */
		uint8_t chk[32], ok = 3;

		if (len < 17 || p->sas.caller || !p->sas.have_c)
			return;
		if (p->sas.state == 1) {		/* a repeat */
			ctl_msg_send(n, p, M_SAS, &ok, 1);
			return;
		}
		sas_commit(chk, pl + 1, p->key_id);
		if (crypto_verify32(chk, p->sas.c)) {
			sas_fail(n, p, "the other end's reveal does not match what it committed to");
			return;
		}
		memcpy(p->sas.na, pl + 1, 16);
		p->sas.have_na = 1;
		sas_words(&p->sas, p->key_id, n->id.key_id);
		sas_ev(n, p);
		ctl_msg_send(n, p, M_SAS, &ok, 1);
		break;
	}
	case 3:						/* acknowledged (caller) */
		p->sas.tries = 99;
		break;
	}
}

void sas_timers(lw_node *n)
{
	int i;

	for (i = 0; i < n->maxpeers; i++) {
		lw_peer *p = &n->peers[i];

		if (p->used && !p->is_sb && p->number[0] && p->cur.valid && p->sas.mode == 0)
			sas_start(n, p);		/* the one place it starts: a peer of a call, direct or relayed, with its session up */
		if (!p->used || p->sas.mode != 1 || !p->cur.valid)
			continue;
		if (p->sas.caller) {
			uint8_t m[33];

			if (!p->sas.have_nb) {
				if (n->now - p->sas.born > SAS_WAIT) {
					sas_none(n, p);
				} else if (n->now >= p->sas.next) {
					m[0] = 0;
					sas_commit(m + 1, p->sas.na, n->id.key_id);
					ctl_msg_send(n, p, M_SAS, m, sizeof m);
					p->sas.next = n->now + 1.0;
				}
			} else if (p->sas.tries < 15 && n->now >= p->sas.next) {
				m[0] = 2;
				memcpy(m + 1, p->sas.na, 16);
				ctl_msg_send(n, p, M_SAS, m, 17);
				p->sas.tries++;
				p->sas.next = n->now + 1.0;
			}
		} else if (p->sas.state == 0) {
			if (!p->sas.have_c && n->now - p->sas.born > SAS_WAIT)
				sas_none(n, p);
			else if (p->sas.have_c && n->now - p->sas.born > 20.0)
				sas_fail(n, p, "the other end did not reveal its half of the safety phrase");
		}
	}
}

void call_peer_up(lw_node *n, lw_peer *p, int dialer, int asked)
{
	p->dialer = dialer;
	p->asked = asked;
	line_call_up(n, p);
}

void node_msg(lw_node *n, lw_peer *p, uint8_t msg, const uint8_t *pl, size_t len)
{
	if (n->sb >= 0 && p == &n->peers[n->sb]) {
		switch (msg) {
		case M_NUMBER:
			if (len >= NUMLEN + 6 && num_wire_ok(pl)) {
				int news = !n->registered || memcmp(n->number, pl, NUMLEN);	/* re-registering on a rekey isn't news */

				memcpy(n->number, pl, NUMLEN);
				n->number[NUMLEN] = 0;
				memcpy(n->refl.ip, pl + NUMLEN, 4);
				n->refl.port = (uint16_t)get16(pl + NUMLEN + 4);
				n->refl.type = CAND_REFL;
				n->refl.fam = 4;
				n->have_refl = n->refl.port != 0;	/* a switchboard reached over IPv6 has nothing to say of our IPv4 address */
				n->registered = 1;
				n->reg_why[0] = 0;
				n->reg_born = p->cur.born;
				n->reg_count++;
				n->sb_caps = len >= NUMLEN + 7 ? pl[NUMLEN + 6] : 0;
				{
					size_t cl;
					const uint8_t *cd = len > NUMLEN + 7 ? tlv_find(pl + NUMLEN + 7, len - NUMLEN - 7, TAG_CODE, &cl) : 0;
					char code[10];

					if (cd && cl >= 1 && cl <= 9) {
						size_t k;

						for (k = 0; k < cl && cd[k] >= '0' && cd[k] <= '9'; k++)
							code[k] = (char)cd[k];
						code[k] = 0;
						if (k == cl && strcmp(code, n->home_code)) {
							memcpy(n->home_code, code, sizeof n->home_code);
							if (n->role)
								ev_emit(n, "{\"event\":\"code-assigned\",\"code\":\"%s\"}", code);
						}
					}
				}
				if (news && !n->role) {
					char f[16];

					fmt_number(f, n->number);
					char fl[40];

					full_number(n, n->number, fl, sizeof fl);
					ev_emit(n, "{\"event\":\"registered\",\"number\":\"%s\",\"full\":\"%s\"}", f, fl);
				}
			}
			return;
		case M_FOUND: {				/* the directory's answer to a LOOKUP */
			uint8_t kind;
			size_t ql, o;
			int cnt, i, rl = 0, dir, limited;
			char q[2 * LW_NAME_MAX + 80], res[2200], first[NUMLEN + 1] = "";

			if (len < 4)
				return;
			dir = pl[0] != 1;
			limited = pl[0] == 2;
			kind = pl[1];
			ql = pl[2];
			if (len < 4 + ql || kind > 1 || ql > 64 || (kind == 0 && ql != 32))
				return;
			cnt = pl[3 + ql];
			o = 4 + ql;
			if (kind == 1) {
				char raw[LW_NAME_MAX + 1] = "";

				memcpy(raw, pl + 3, ql > LW_NAME_MAX ? LW_NAME_MAX : ql);
				json_esc(q, sizeof q, raw);
			} else
				lw_hex(q, pl + 3, 32);
			res[0] = 0;
			for (i = 0; i < cnt && i < 8; i++) {
				char num[NUMLEN + 1], f[16], kh[65], nm[LW_NAME_MAX + 1] = "", en[2 * LW_NAME_MAX + 8];
				size_t nl;

				if (o + NUMLEN + 33 > len || !num_wire_ok(pl + o))
					break;
				nl = pl[o + NUMLEN + 32];
				if (o + NUMLEN + 33 + nl > len || !name_ok(pl + o + NUMLEN + 33, nl))
					break;
				memcpy(nm, pl + o + NUMLEN + 33, nl);
				memcpy(num, pl + o, NUMLEN);
				num[NUMLEN] = 0;
				if (!i)
					memcpy(first, num, sizeof first);
				fmt_number(f, num);
				lw_hex(kh, pl + o + NUMLEN, 32);
				json_esc(en, sizeof en, nm);
				rl += snprintf(res + rl, sizeof res - (size_t)rl, "%s{\"number\":\"%s\",\"key_id\":\"%s\",\"name\":\"%s\"}",
					       i ? "," : "", f, kh, en);
				o += NUMLEN + 33 + nl;
			}
			ev_emit(n, "{\"event\":\"found\",\"query\":\"%s\",\"directory\":%s,\"limited\":%s,\"results\":[%s]}", q, dir ? "true" : "false",
				limited ? "true" : "false", res);
			if (limited && n->look.active) {
				n->look.active = 0;
				ev_emit(n, "{\"event\":\"call-failed\",\"reason\":\"too many directory lookups: wait a moment\"}");
			} else if (n->look.active && kind == 0 && n->look.kind == 0 && ql == 32 && !memcmp(n->look.key, pl + 3, 32)) {
				char err[100];

				n->look.active = 0;
				if (!dir)
					ev_emit(n, "{\"event\":\"call-failed\",\"reason\":\"this switchboard has no directory\"}");
				else if (!first[0])
					ev_emit(n, "{\"event\":\"call-failed\",\"reason\":\"that address is not listed in the directory\"}");
				else if (call_dial(n, first, 0, err, sizeof err))
					ev_emit(n, "{\"event\":\"call-failed\",\"reason\":\"%s\"}", err);
			}
			return;
		}
		case M_HBACK:
			if (len >= 6) {
				memcpy(n->refl.ip, pl, 4);
				n->refl.port = (uint16_t)get16(pl + 4);
				n->refl.type = CAND_REFL;
				n->refl.fam = 4;
				n->have_refl = n->refl.port != 0;
			}
			return;
		case M_REFUSED: {
			char r[80];
			size_t k;

			snprintf(r, sizeof r, "%.*s", (int)(len > 70 ? 70 : len), (const char *)pl);
			for (k = 0; r[k]; k++)		/* text from the switchboard: printable ASCII and nothing else (no control character: it is shown on a terminal), then escaped, because it goes into JSON */
				if ((unsigned char)r[k] < 0x20 || (unsigned char)r[k] > 0x7e)
					r[k] = '?';
			n->reg_refused = p->cur.born;	/* don't hammer: try again on the next session */
			json_esc(n->reg_why, sizeof n->reg_why, r);
			ev_emit(n, "{\"event\":\"register-refused\",\"reason\":\"%s\"}", n->reg_why);
			return;
		}
		case M_RING: {
			int nc = 0, pc, cn, admitted = 0, i;
			char f[16], ph[120];
			uint8_t kid[32], reply[9];
			lw_cand cc[MAXCANDS];
			char num[NUMLEN + 1];
			const uint8_t *admit = 0;
			size_t base = 8 + NUMLEN + LW_BUNDLE;
			lw_call *c, *mine;

			if (len < base + 1 || !num_wire_ok(pl + 8))
				return;
			memcpy(num, pl + 8, NUMLEN);
			num[NUMLEN] = 0;
			memcpy(reply, pl, 8);
			if ((cn = cands_get(n, pl + base, len - base, cc, &nc, 0)) < 0)
				return;
			{
				size_t al;

				if ((admit = tlv_find(pl + base + cn, len - base - (size_t)cn, TAG_ADMIT, &al)) && al != ADMIT_LEN)
					admit = 0;
			}
			lw_h(kid, pl + 8 + NUMLEN, LW_BUNDLE);
			fmt_number(f, num);
			if (line_evicted(n, kid)) {		/* it was put off the line: it stays off */
				reply[8] = V_REJECT;
				ctl_msg_send(n, p, M_ANSWER, reply, 9);
				ev_emit(n, "{\"event\":\"call-failed\",\"number\":\"%s\",\"reason\":\"refused a call from a node evicted from the line\"}", f);
				return;
			}
			pc = pin_check(n, num, kid);
			if (pc < 0) {			/* the number answered with a different key than before */
				reply[8] = V_REJECT;
				ctl_msg_send(n, p, M_ANSWER, reply, 9);
				ev_emit(n, "{\"event\":\"key-changed\",\"number\":\"%s\",\"action\":\"refused the call\"}", f);
				return;
			}
			admitted = line_admit_ok(n, admit, kid);
			if ((mine = call_out_for(n, num))) {	/* glare: we are dialing each other. The lower key id's call stands */
				if (memcmp(n->id.key_id, kid, 32) < 0) {
					reply[8] = V_BUSY;
					ctl_msg_send(n, p, M_ANSWER, reply, 9);
					return;
				}
				call_end(mine);
			}
			for (i = 0; i < n->ncalls; i++)		/* the same call twice */
				if (n->calls[i].state != CALL_IDLE && !memcmp(n->calls[i].id, pl, 8))
					return;
			if ((!admitted && interactive(n)) || !(c = call_slot(n))) {
				reply[8] = V_BUSY;		/* busy: answer without disturbing what is in progress */
				ctl_msg_send(n, p, M_ANSWER, reply, 9);
				return;
			}
			c->state = CALL_RINGING;
			c->name[0] = 0;
			{
				size_t nl;
				const uint8_t *nm = tlv_find(pl + base + cn, len - base - (size_t)cn, TAG_NAME, &nl);

				if (nm && name_ok(nm, nl)) {	/* a claim: shown as one, and never trusted for anything */
					memcpy(c->name, nm, nl);
					c->name[nl] = 0;
				}
			}
			c->admitted = admitted;
			c->has_admit = admit != 0;	/* the hub of a managed line passes it on, as the operator signed it */
			if (admit)
				memcpy(c->admit, admit, ADMIT_LEN);
			c->auto_ = admitted;
			memcpy(c->id, pl, 8);
			memcpy(c->number, num, NUMLEN + 1);
			memcpy(c->bundle, pl + 8 + NUMLEN, LW_BUNDLE);
			memcpy(c->pc, cc, sizeof cc);
			c->npc = nc;
			c->deadline = n->now + 60.0;
			{
				char hx[17], kh[65];

				lw_hex(hx, c->id, 8);
				lw_hex(kh, kid, 32);
				char en[2 * LW_NAME_MAX + 8];

				json_esc(en, sizeof en, c->name);
				ev_emit(n, "{\"event\":\"ring\",\"call\":\"%s\",\"from\":\"%s\",\"name\":\"%s\",\"key_id\":\"%s\",\"known\":%s,\"admit\":%s,\"why\":\"%s\"}",
					hx, f, en, kh, pc ? "true" : "false", admitted ? "true" : "false", admitted ? "" : line_why(n, admit, kid));
			}
			if (n->cfg.leaf) {		/* a leaf lets in only the numbers it asked for, whatever the script would say: the rest of the line may ring it and is refused, unheard */
				int k, ok = 0;

				for (k = 0; k < 8; k++)
					if (!strcmp(n->asked[k], num))
						ok = 1;
				for (k = 0; k < 16 && !ok; k++)		/* or the other box of a pair that one it asked for has vouched for (ADR 0092) */
					if (!crypto_verify32(n->vouched[k], kid))
						ok = 1;
				if (!ok) {
					send_answer(n, c, V_REJECT);
					call_end(c);
					return;
				}
			}
			if (n->cfg.answer == 1) {	/* the script's policy for a node that has none: a member of our line is let in, nobody else is */
				send_answer(n, c, admitted ? V_ACCEPT : V_REJECT);
				if (!admitted)
					call_end(c);
			}
			return;
		}
		case M_GO: {
			int nc = 0, role, delay, gostrict = 0;
			char num[NUMLEN + 1], f[16];
			uint8_t kid[32];
			lw_cand cc[MAXCANDS];
			lw_peer *q;
			lw_call *c;
			size_t o = 8 + 1 + 2 + NUMLEN + 32;

			if (len < o + LW_BUNDLE + 1 || !num_wire_ok(pl + 11))
				return;
			role = pl[8];
			delay = (int)get16(pl + 9);
			memcpy(num, pl + 11, NUMLEN);
			num[NUMLEN] = 0;
			if (!(c = call_by_id(n, pl))) {		/* the caller never saw the id: the number it dialed identifies the call */
				if (!(c = call_out_for(n, num)))
					return;
				memcpy(c->id, pl, 8);
			}
			if (c->state != CALL_OUT && (c->state != CALL_RINGING || !c->answered))	/* nothing connects to a ring that was not answered */
				return;
			if (cands_get(n, pl + o + LW_BUNDLE, len - o - LW_BUNDLE, cc, &nc, &gostrict) < 0)
				return;
			lw_h(kid, pl + o, LW_BUNDLE);
			fmt_number(f, num);
			if (pin_check(n, num, kid) < 0) {
				ev_emit(n, "{\"event\":\"key-changed\",\"number\":\"%s\",\"action\":\"call dropped\"}", f);
				call_end(c);
				return;
			}
			if (!(q = peer_by_key(n, kid)))
				q = peer_add(n, pl + o);
			else if (q->cur.valid && !q->relayed) {	/* already connected: this call has nothing to add */
				call_end(c);
				return;
			}
			if (!q) {
				ev_emit(n, "{\"event\":\"call-failed\",\"reason\":\"peer table full\"}");
				call_end(c);
				return;
			}
			memcpy(q->number, num, NUMLEN + 1);
			memcpy(c->number, num, NUMLEN + 1);
			memcpy(c->token, pl + 11 + NUMLEN, 32);
			memcpy(c->pc, cc, sizeof cc);
			c->npc = nc;
			c->peer_strict = gostrict;
			c->peer = (int)(q - n->peers);
			c->we_caller = role == 1;
			c->state = CALL_PUNCH;
			c->start_at = n->now + delay / 1000.0;
			c->next_punch = c->start_at;
			c->deadline = c->start_at + 8.0;
			if ((n->nat == 2) != c->peer_strict)	/* one end is strict and the other is not: there is a way, and it takes longer */
				c->deadline = c->start_at + 17.0;
			c->have_verified = 0;
			return;
		}
		case M_REJECTED:
			if (len >= 9 + NUMLEN && num_wire_ok(pl + 9)) {
				char num[NUMLEN + 1];
				lw_call *c;

				memcpy(num, pl + 9, NUMLEN);
				num[NUMLEN] = 0;
				c = call_by_id(n, pl);
				if (!c || c->state != CALL_OUT)
					c = call_out_for(n, num);
				if (c && c->state == CALL_OUT) {
					char f[16];

					fmt_number(f, c->number);
					if (!c->auto_)	/* a mesh call that fails is retried quietly */
						ev_emit(n, "{\"event\":\"call-failed\",\"number\":\"%s\",\"reason\":\"%s\"}", f, reason_str(pl[8]));
					else if (pl[8] == R_DECLINED) {		/* a member that refuses the mesh's call is a leaf: it is called less and less often (ADR 0097) */
						int j;

						for (j = 0; j < n->line.nm; j++)
							if (!strcmp(n->line.m[j].number, c->number) && n->line.m[j].declined < 100)
								n->line.m[j].declined++;
					}
					call_end(c);
				}
			}
			return;
		}
		return;
	}
	if (msg == M_BYE) {				/* the other end hung up (leave = it also left the line) */
		char f[16];
		int i, idx = (int)(p - n->peers);

		fmt_number(f, p->number);
		ev_emit(n, "{\"event\":\"hangup\",\"number\":\"%s\",\"by\":\"them\"}", f);
		if (len >= 1 && pl[0])
			line_member_left(n, p->key_id);
		for (i = 0; i < n->ncalls; i++)
			if (n->calls[i].state != CALL_IDLE && n->calls[i].peer == idx)
				call_end(&n->calls[i]);
		peer_drop(n, p);
		return;
	}
	if (msg == M_SAS) {
		sas_input(n, p, pl, len);
		return;
	}
	if (p->admit_by && msg != M_ADMIT && msg != M_LINEHELLO && msg != M_LINE && msg != M_EVICT && msg != M_ROLL && msg != M_BYE && msg != M_SAS)
		return;					/* a member that has not shown an admit does not relay, share or answer for anyone (docs/adr/0066) */
	if (msg == M_EXIT) {
		exit_msg(n, p, pl, len);
		return;
	}
	if (msg == M_SITE) {
		site_vouch(n, p, pl, len);
		return;
	}
	if ((msg >= M_LINEHELLO && msg <= M_LINEKEY && msg != M_RELAY_REQ && msg != M_RELAY_OK) || msg == M_ADMIT || msg == M_ROLL)
		line_msg(n, p, msg, pl, len);
	else if (msg == M_RELAY_REQ || msg == M_RELAY_OK || msg == M_RELAY_NO)
		relay_msg(n, p, msg, pl, len);
}

/* A splice box that has a site group tells its switchboard which it is and who shares its segment: when that changes, and every 30 s while it holds (the switchboard forgets a claim it has not heard for two minutes). Display only: nothing is decided by it. */
static void site_info_timer(lw_node *n)
{
	lw_peer *s = sbp(n);
	uint8_t b[2 + 8 * 32];
	size_t l = 2;
	int i, c = 0;

	if (!n->splice || !n->have_site_key || n->cfg.no_site_info || !s || !s->cur.valid || !n->registered)
		return;
	b[0] = n->standby ? 2 : 1;
	for (i = 0; i < SITE_MEMBERS && c < 8; i++)
		if (n->site[i].used && n->now - n->site[i].seen <= 3.5) {
			memcpy(b + l, n->site[i].key_id, 32);
			l += 32;
			c++;
		}
	b[1] = (uint8_t)c;
	if (!c)					/* alone on its segment: there is no pair to show */
		return;
	if (l == n->siteinfo_len && !memcmp(b, n->siteinfo_last, l) && n->now - n->siteinfo_t < 30.0)
		return;
	memcpy(n->siteinfo_last, b, l);
	n->siteinfo_len = l;
	n->siteinfo_t = n->now;
	ctl_msg_send(n, s, M_SITEINFO, b, l);
}

/* Registering with our switchboard (a switchboard registering with its registry of codes does the same, once). */
void registration_timers(lw_node *n)
{
	site_info_timer(n);
	lw_peer *s = sbp(n);

	if (s) {
		int need = (n->registered ? n->reg_born != s->cur.born : 1) && n->reg_refused != s->cur.born;	/* a refusal is waited out on a registered node too: it was asked again every 6 s, 2 strikes each (docs/adr/0071) */

		if (need && n->now >= n->next_reg) {
			uint8_t b[1 + 64 + 2 + LW_NAME_MAX + 2 + 2 + 2];
			size_t tl = strlen(n->cfg.token), o = 1 + tl;

			b[0] = (uint8_t)tl;
			memcpy(b + 1, n->cfg.token, tl);
			if (n->role)				/* a switchboard asking the registry for its code */
				o += (size_t)tlv_put(b + o, TAG_SWITCHBOARD, 0, 0);
			if (n->cfg.name[0])
				o += (size_t)tlv_put(b + o, TAG_NAME, n->cfg.name, strlen(n->cfg.name));
			if (n->cfg.listed)
				o += (size_t)tlv_put(b + o, TAG_LISTED, 0, 0);
			if (!n->role)				/* a node tells its switchboard that it can take a control message in two parts: then a RING with an admit need not be a datagram of 1500 bytes */
				o += (size_t)tlv_put(b + o, TAG_CTLFRAG, 0, 0);
			ctl_msg_send(n, s, M_REGISTER, b, o);
			n->next_reg = n->now + 6.0;		/* past the switchboard's one registration in five seconds */
		} else if (n->registered && !n->role && n->now >= n->next_hb) {
			uint8_t b[1 + MAXCANDS * CANDWIRE];
			lw_cand cc[MAXCANDS];
			int nc = gather(n, cc, MAXCANDS);

			ctl_msg_send(n, s, M_HEARTBEAT, b, (size_t)cands_put(n, b, cc, nc));
			n->next_hb = n->now + (n->keepalive > HB_MAX ? HB_MAX : n->keepalive);	/* the switchboard counts a node online if it was heard within 80 s, and only a heartbeat is hearing it: a long keep-alive (a phone's battery saver) must not make presence lapse (ADR 0099) */
		} else if (n->registered && !n->role && n->have_refl && n->now >= n->next_echo) {
			if (n->echo_tries >= 4) {		/* no answer: the switchboard has no second port, or a firewall hides it */
				n->echo_tries = 0;
				n->next_echo = n->now + 600.0;
			} else
				echo_ask(n, s);
		}
	}
}

/* A switchboard that never answers is said so, and why as far as can be told (docs/adr/0048): a handshake that gets no reply is otherwise retried in
 * silence. After 12 s without a session, the echo port of the switchboard's host (its port + 1, answered for anyone, no handshake) is asked once;
 * at 15 s the node tells whether that host answers (the switchboard itself is ignoring this node: a ban, or the wrong key) or not (nothing comes back). */
static void sb_quiet_timers(lw_node *n)
{
	lw_peer *p;

	if (n->role || n->sb < 0)
		return;
	if (sbp(n)) {
		n->sb_quiet = 0;
		n->sb_probe = 0;
		n->sb_quiet_host = 0;
		n->sb_big = 0;
		return;
	}
	if (!n->sb_quiet)
		n->sb_quiet = n->now;
	p = &n->peers[n->sb];
	if (n->sb_probe == 0 && n->now - n->sb_quiet >= 12.0 && p->ep.ss_family == AF_INET && n->udp >= 0) {
		uint8_t q[40] = { T_ECHO };
		struct sockaddr_in a;

		lw_rand(n->sb_probe_nonce, 8);
		memcpy(q + 1, n->sb_probe_nonce, 8);
		memcpy(&a, &p->ep, sizeof a);
		echo_send(n, &a, q, sizeof q);
		n->sb_probe = 1;
	}
	if (n->sb_probe == 2 && n->sb_big == 0 && n->udp >= 0) {
		/* The small one came back: now one as large as a handshake datagram (4 + HS_CHUNK + 32 bytes, 1276 on the wire), which tells a path that loses
		 * large or fragmented UDP from a switchboard that is ignoring this node. The echo port answers any request of 40 bytes or more with 15. */
		uint8_t q[4 + HS_CHUNK + 32];
		struct sockaddr_in a;

		memset(q, 0, sizeof q);
		q[0] = T_ECHO;
		lw_rand(n->sb_big_nonce, 8);
		memcpy(q + 1, n->sb_big_nonce, 8);
		memcpy(&a, &p->ep, sizeof a);
		echo_send(n, &a, q, sizeof q);
		n->sb_big = 1;
		n->sb_big_t = n->now;
	}
	if (n->sb_probe != 3 && n->now - n->sb_quiet >= 15.0 && !(n->sb_big == 1 && n->now - n->sb_big_t < 2.0)) {
		char ep[64];
		int h = n->sb_probe != 2 ? (p->ep.ss_family == AF_INET ? 1 : 0) : n->sb_big == 2 ? 2 : 3;
		static const char *const HN[] = { "untested", "silent", "answers", "large-lost" };

		addr_str(&p->ep, ep, sizeof ep);
		ev_emit(n, "{\"event\":\"switchboard-silent\",\"ep\":\"%s\",\"host\":\"%s\"}", ep, HN[h]);
		n->sb_quiet_host = h;
		n->sb_probe = 3;
	}
}

void node_timers(lw_node *n)
{
	int i;

	road_timers(n);
	registration_timers(n);
	sb_quiet_timers(n);
	sb_resolve_timers(n);
	sas_timers(n);
	pmp_timers(n);
	spray_reap(n);
	if (n->look.active && n->now - n->look.t > 5.0) {
		n->look.active = 0;
		ev_emit(n, "{\"event\":\"call-failed\",\"reason\":\"the directory did not answer\"}");
	}
	for (i = 0; i < n->ncalls; i++) {
		lw_call *c = &n->calls[i];

		switch (c->state) {
		case CALL_OUT:
			if (!sbp(n) || sbp(n)->cur.born != c->sb_born) {	/* the switchboard session it was made on is gone: nobody will answer it, and waiting out 65 s would
										 * hold the line back from dialling again (docs/adr/0061) */
				char f[16];

				fmt_number(f, c->number);
				if (!c->auto_)
					ev_emit(n, "{\"event\":\"call-failed\",\"number\":\"%s\",\"reason\":\"the switchboard was lost while dialing\"}", f);
				call_end(c);
				break;
			}
			if (n->now > c->deadline) {
				char f[16];

				fmt_number(f, c->number);
				if (!c->auto_)
					ev_emit(n, "{\"event\":\"call-failed\",\"number\":\"%s\",\"reason\":\"no answer\"}", f);
				call_end(c);
			}
			break;
		case CALL_RINGING:
			if (n->now > c->deadline) {		/* nobody picked up: refuse */
				send_answer(n, c, V_REJECT);
				ev_emit(n, "{\"event\":\"call-failed\",\"reason\":\"you did not pick up\"}");
				call_end(c);
			}
			break;
		case CALL_UP:
			if (c->peer >= 0 && !n->peers[c->peer].cur.valid) {
				/* The session is gone (the dead-peer timer, or keys past their limit) and nothing has replaced it
				 * for a grace period: the other end has died or the path has. Say so; the script decides whether
				 * to dial again, and a line's mesh maintainer does so by itself. */
				if (!c->lost_t)
					c->lost_t = n->now;
				else if (n->now - c->lost_t > 2.0 * n->keepalive) {
					char f[16];

					fmt_number(f, c->number);
					ev_emit(n, "{\"event\":\"call-lost\",\"number\":\"%s\",\"we_called\":%s,\"reason\":\"no answer from the other end\"}",
						f, c->we_caller ? "true" : "false");
					peer_drop(n, &n->peers[c->peer]);
					call_end(c);
				}
			} else
				c->lost_t = 0;
			break;
		case CALL_PUNCH:
		case CALL_SETUP:
			if (c->peer >= 0 && n->peers[c->peer].cur.valid && !n->peers[c->peer].relayed) {
				char f[16], ep[64], ph[120];
				lw_peer *pe = &n->peers[c->peer];
				const uint8_t *pk = pe->key_id;

				fmt_number(f, c->number);
				if (c->auto_ && line_number_is(n, c->number, pk) < 0) {	/* a mesh call went to the number a member's record gave, and a key that is not that member's answered: the record
											 * was somebody's claim (docs/adr/0064). Nothing is pinned to it and the line is not told. */
					ev_emit(n, "{\"event\":\"member-mismatch\",\"number\":\"%s\"}", f);
					peer_drop(n, pe);
					call_end(c);
					break;
				}
				addr_str(&pe->ep, ep, sizeof ep);
				pin_add(n, c->number, pk);		/* the session is proven; the number now belongs to this key */
				c->state = CALL_UP;
				ev_emit(n, "{\"event\":\"connected\",\"number\":\"%s\",\"path\":\"direct\",\"ep\":\"%s\"}", f, ep);
				call_peer_up(n, pe, c->we_caller, c->we_caller && !c->auto_);
				break;
			}
			if (c->state == CALL_PUNCH && n->now >= c->start_at && n->now >= c->next_punch) {
				punch_send(n, c);
				c->next_punch = n->now + 0.1;
			}
			if (c->state == CALL_PUNCH)
				spray_step(n, c);
			if (n->now > c->deadline) {
				char f[16];

				fmt_number(f, c->number);
				if (!c->auto_)
					ev_emit(n, "{\"event\":\"call-failed\",\"number\":\"%s\",\"reason\":\"no direct path (%s)\"}", f,
						n->nat == 2 ? "this network's NAT is strict: it makes a new mapping for every destination" : "both sides behind strict NAT?");
				if (c->peer >= 0 && !n->peers[c->peer].relayed)
					peer_drop(n, &n->peers[c->peer]);
				spray_close(n);
				call_end(c);
			}
			break;
		}
	}
	for (i = 0; i < n->maxpeers; i++) {
		lw_peer *p = &n->peers[i];
		const lw_peer *v;
		char f[16];

		if (!p->used || !p->relayed)
			continue;
		v = &n->peers[p->via_peer];
		fmt_number(f, p->number);
		if (!v->used || memcmp(v->key_id, p->via_kid, 32) || !v->cur.valid) {	/* the relay is gone: so is this path */
			if (p->announced)
				ev_emit(n, "{\"event\":\"call-lost\",\"number\":\"%s\",\"we_called\":%s,\"reason\":\"the relay went away\"}", f, p->dial ? "true" : "false");
			peer_drop(n, p);
			continue;
		}
		if (p->cur.valid && !p->announced) {
			char fv[16];

			p->announced = 1;
			fmt_number(fv, v->number);
			ev_emit(n, "{\"event\":\"connected\",\"number\":\"%s\",\"path\":\"relay\",\"via\":\"%s\"}", f, fv);
			call_peer_up(n, p, p->dial, p->dial);
		}
		if (p->announced && !p->cur.valid) {
			if (!p->lost_t)
				p->lost_t = n->now;
			else if (n->now - p->lost_t > 2.0 * n->keepalive) {
				ev_emit(n, "{\"event\":\"call-lost\",\"number\":\"%s\",\"we_called\":%s,\"reason\":\"no answer from the other end\"}", f, p->dial ? "true" : "false");
				peer_drop(n, p);
				continue;
			}
		} else
			p->lost_t = 0;
		if (!p->announced && !p->cur.valid && n->now - p->touched > 40.0) {	/* the session never came up */
			peer_drop(n, p);
			continue;
		}
		/* keep trying for a direct path, less often each time */
		if (p->cur.valid && n->now >= p->next_direct && !call_for_number(n, p->number) && n->registered) {
			char err[80];
			double wait = (double)n->cfg.direct_retry * (double)(1 << (p->direct_tries < 4 ? p->direct_tries : 4));

			if (wait > 600.0 && n->cfg.direct_retry <= 600)
				wait = 600.0;
			if (!call_dial(n, p->number, 1, err, sizeof err))
				p->direct_tries++;
			p->next_direct = n->now + wait;
		}
	}
	relay_timers(n);
	line_timers(n);
	exit_timers(n);
}

/* ---- commands from the control socket ---------------------------------------- */

/* The ringing call a command means: the one named by a call id prefix, else the only one (a person's, if several). */
static lw_call *ringing_for(lw_node *n, const char *prefix, const char **why)
{
	lw_call *found = 0, *person = 0;
	int i, matches = 0, persons = 0;

	for (i = 0; i < n->ncalls; i++) {
		lw_call *c = &n->calls[i];
		char hx[17];

		if (c->state != CALL_RINGING)
			continue;
		lw_hex(hx, c->id, 8);
		if (prefix[0] && strncmp(hx, prefix, strlen(prefix)))
			continue;
		matches++;
		found = c;
		if (!c->admitted) {
			persons++;
			person = c;
		}
	}
	if (!matches) {
		*why = "nothing is ringing";
		return 0;
	}
	if (matches == 1)
		return found;
	if (!prefix[0] && persons == 1)
		return person;
	*why = "several calls are ringing: name one by its call id";
	return 0;
}

int node_cmd(lw_node *n, const char *line, char *out, size_t cap)
{
	lw_peer *s = sbp(n);
	int r;

	if ((r = line_cmd(n, line, out, cap)) >= 0)		/* evict, peers */
		return r;
	if (!strncmp(line, "lookup ", 7) || (!strncmp(line, "dial lw1", 8))) {	/* the directory, by full address or by name; dialing waits on it */
		int dial = line[0] == 'd';
		const char *q = line + (dial ? 5 : 7);
		uint8_t b[1 + 64];
		size_t ql;

		if (!s || !n->registered)
			return LW_SN(out, cap, "{\"error\":\"no dial tone: not registered with a switchboard\"}\n");
		if (!(n->sb_caps & CAPS_DIRECTORY))
			return LW_SN(out, cap, "{\"error\":\"this switchboard has no directory\"}\n");
		if (dial && n->look.active && n->now - n->look.t < 5.0)
			return LW_SN(out, cap, "{\"error\":\"already looking an address up\"}\n");
		if (!lw_address_parse(q, b + 1)) {
			b[0] = 0;
			ql = 32;
		} else if (dial) {
			return LW_SN(out, cap, "{\"error\":\"not a full address (lw1 and 52 characters)\"}\n");
		} else {
			ql = strlen(q);
			if (ql < 3 || ql > LW_NAME_MAX || !name_ok((const uint8_t *)q, ql))
				return LW_SN(out, cap, "{\"error\":\"a name to look for is 3 to %d characters\"}\n", LW_NAME_MAX);
			b[0] = 1;
			memcpy(b + 1, q, ql);
		}
		if (dial) {
			n->look.active = 1;
			n->look.kind = 0;
			n->look.t = n->now;
			memcpy(n->look.key, b + 1, 32);
		}
		ctl_msg_send(n, s, M_LOOKUP, b, 1 + ql);
		return LW_SN(out, cap, "{\"%s\":\"asked\"}\n", dial ? "call" : "lookup");
	}
	if (!strncmp(line, "dial ", 5)) {
		char num[NUMLEN + 1], f[16], err[160];

		if (parse_full(n, line + 5, num, err, sizeof err))
			return LW_SN(out, cap, "{\"error\":\"%s\"}\n", err);
		if (call_dial(n, num, 0, err, sizeof err))
			return LW_SN(out, cap, "{\"error\":\"%s\"}\n", err);
		fmt_number(f, num);
		return LW_SN(out, cap, "{\"call\":\"dialing\",\"number\":\"%s\"}\n", f);
	}
	if (!strncmp(line, "pickup", 6) || !strncmp(line, "reject", 6)) {
		int accept = line[0] == 'p';
		const char *why = "";
		lw_call *c = ringing_for(n, line[6] == ' ' ? line + 7 : "", &why);

		if (!c || !s)
			return LW_SN(out, cap, "{\"error\":\"%s\"}\n", c ? "no switchboard" : why);
		send_answer(n, c, accept ? V_ACCEPT : V_REJECT);
		if (!accept)
			call_end(c);
		return LW_SN(out, cap, "{\"call\":\"%s\"}\n", accept ? "answered" : "rejected");
	}
	if (!strncmp(line, "who ", 4)) {		/* everything this node knows about a number: nothing is asked of the switchboard */
		char num[NUMLEN + 1], f[16], addr[60], kh[65], ph[120] = "";
		const uint8_t *kid = 0;
		const lw_peer *p;
		const lw_member *m = 0;
		char perr[160];
		int i, pinned = 0, len;

		if (parse_full(n, line + 4, num, perr, sizeof perr))
			return LW_SN(out, cap, "{\"error\":\"%s\"}\n", perr);
		fmt_number(f, num);
		if (!strcmp(num, n->number))
			kid = n->id.key_id;
		for (i = 0; i < n->npins && !kid; i++)
			if (pin_home(n, i) && !strcmp(n->pins[i].number, num)) {
				kid = n->pins[i].key_id;
				pinned = 1;
			}
		p = peer_by_number(n, num);
		if (!kid && p)
			kid = p->key_id;
		for (i = 0; i < n->line.nm && !kid; i++)
			if (!strcmp(n->line.m[i].number, num))
				kid = n->line.m[i].key_id;
		if (!kid)
			return LW_SN(out, cap, "{\"error\":\"%s is not known here: nothing has been called, pinned or listed on your line\"}\n", f);
		if (n->line.have)
			m = line_member(n, kid);
		lw_address(addr, kid);
		lw_hex(kh, kid, 32);
		if (p && p->cur.valid && p->sas.mode == 1)	/* the committed phrase: its words once the reveal is in, nothing before */
			snprintf(ph, sizeof ph, "%s", p->sas.state == 1 ? p->sas.words : "");
		len = LW_SN(out, cap, "{\"number\":\"%s\",\"you\":%s,\"key_id\":\"%s\",\"address\":\"%s\",\"pinned\":%s,\"line_member\":%s,"
			"\"connected\":%s,\"path\":\"%s\",\"phrase\":\"%s\"}\n", f, kid == n->id.key_id ? "true" : "false", kh, addr,
			pinned ? "true" : "false", m ? "true" : "false", p && p->cur.valid ? "true" : "false",
			p && p->cur.valid ? (p->relayed ? "relay" : "direct") : "", ph);
		return len;
	}
	if (!strncmp(line, "unpin ", 6)) {
		char num[NUMLEN + 1], f[16], perr[160];

		if (parse_full(n, line + 6, num, perr, sizeof perr))
			return LW_SN(out, cap, "{\"error\":\"%s\"}\n", perr);
		fmt_number(f, num);
		if (!pin_remove(n, num))
			return LW_SN(out, cap, "{\"error\":\"%s was not pinned\"}\n", f);
		return LW_SN(out, cap, "{\"unpinned\":\"%s\"}\n", f);
	}
	if (!strncmp(line, "asked ", 6)) {	/* a number the person has chosen to be joined to (the phone's list): it may answer DHCP for us whether or not we have dialled it yet */
		char num[NUMLEN + 1], f[16], perr[160];

		if (parse_full(n, line + 6, num, perr, sizeof perr))
			return LW_SN(out, cap, "{\"error\":\"%s\"}\n", perr);
		asked_add(n, num);
		fmt_number(f, num);
		return LW_SN(out, cap, "{\"asked\":\"%s\"}\n", f);
	}
	if (!strcmp(line, "partners")) {	/* the boxes a member we asked for has vouched for as on its own segment (the other box of a pair), as numbers: what a phone's app keeps, to reach the pair when the box it dials is dead (ADR 0094) */
		int i, j, len, any = 0;
		static const uint8_t none[32] = {0};

		len = lw_app(out, cap, 0, "{\"partners\":[");
		for (i = 0; i < 16; i++) {
			if (!memcmp(n->vouched[i], none, 32))
				continue;
			for (j = 0; j < n->line.nm; j++)
				if (!memcmp(n->line.m[j].key_id, n->vouched[i], 32) && n->line.m[j].number[0]) {
					char f[16];

					fmt_number(f, n->line.m[j].number);
					len = lw_app(out, cap, len, "%s\"%s\"", any ? "," : "", f);
					any = 1;
				}
		}
		len = lw_app(out, cap, len, "]}\n");
		return len;
	}
	if (!strcmp(line, "road")) {		/* a phone is told by its system that the network changed, and the engine cannot always see it for itself */
		road_kick(n);
		return LW_SN(out, cap, "{\"road\":\"kicked\"}\n");
	}
	if (!strncmp(line, "hangup", 6)) {
		char num[NUMLEN + 1] = "", perr[160];
		int i, any = 0, leave;

		if (line[6] == ' ' && parse_full(n, line + 7, num, perr, sizeof perr))
			return LW_SN(out, cap, "{\"error\":\"%s\"}\n", perr);
		leave = !num[0] && n->line.have;		/* no number: hang up on everyone, and leave the line */
		for (i = 0; i < n->ncalls; i++) {
			lw_call *c = &n->calls[i];

			if (c->state == CALL_IDLE || (num[0] && strcmp(c->number, num)))
				continue;
			any = 1;
			if (c->state == CALL_RINGING)
				send_answer(n, c, V_REJECT);
			if (c->peer >= 0) {
				lw_peer *p = &n->peers[c->peer];
				char f[16];
				uint8_t lv = (uint8_t)leave;

				if (p->cur.valid)
					ctl_msg_send(n, p, M_BYE, &lv, 1);
				fmt_number(f, p->number);
				ev_emit(n, "{\"event\":\"hangup\",\"number\":\"%s\",\"by\":\"us\"}", f);
				peer_drop(n, p);
			}
			call_end(c);
		}
		if (leave)
			line_leave(n);
		if (!any)
			return LW_SN(out, cap, "{\"error\":\"no call\"}\n");
		return LW_SN(out, cap, "{\"call\":\"hung up\"}\n");
	}
	return LW_SN(out, cap, "{\"error\":\"unknown request\"}\n");
}

/* Registration usually completes within milliseconds of the worker starting, before a script has subscribed
 * to the events: so a new subscriber is told where things stand, as the events it would have seen. */
int node_replay(lw_node *n, char *o, size_t cap)
{
	char f[16], fl[40];
	int len = 0;

	if (n->registered) {
		fmt_number(f, n->number);
		full_number(n, n->number, fl, sizeof fl);
		len = LW_SN(o, cap, "{\"event\":\"registered\",\"number\":\"%s\",\"full\":\"%s\"}\n", f, fl);
	} else if (n->reg_why[0])
		len = LW_SN(o, cap, "{\"event\":\"register-refused\",\"reason\":\"%s\"}\n", n->reg_why);
	return len + line_replay(n, o + len, cap - (size_t)len);
}

int node_status_json(lw_node *n, char *o, size_t cap)
{
	char codes_json[48] = "", kid[65], ep[64], num[16] = "", fullnum[40] = "", sbs[24], refl[64] = "", mapped[64];
	char nm[2 * LW_NAME_MAX + 8];
	const char *cs = "idle";
	int len, i, any = 0;

	json_esc(nm, sizeof nm, n->cfg.name);
	for (i = 0; i < n->ncalls; i++) {		/* one word for the calls as a whole: the most urgent first */
		const lw_call *k = &n->calls[i];

		if (k->state == CALL_OUT && !k->auto_)
			cs = "dialing";
		else if (k->state == CALL_RINGING && !k->admitted && strcmp(cs, "dialing"))
			cs = "ringing";
		else if ((k->state == CALL_PUNCH || k->state == CALL_SETUP) && !strcmp(cs, "idle"))
			cs = "connecting";
		else if (k->state == CALL_UP && !strcmp(cs, "idle"))
			cs = "up";
	}
	lw_hex(kid, n->id.key_id, 32);
	if (n->number[0]) {
		fmt_number(num, n->number);
		full_number(n, n->number, fullnum, sizeof fullnum);
	}
	if (n->sb >= 0) {			/* the codes our switchboard answers to: the registry's, if it has one, and the derived one */
		char dc[9];

		sb_code(n->peers[n->sb].key_id, dc);
		snprintf(codes_json, sizeof codes_json, "%s%s%s\"%s\"", n->home_code[0] ? "\"" : "", n->home_code, n->home_code[0] ? "\"," : "", dc);
	}
	snprintf(sbs, sizeof sbs, "%s", n->sb < 0 ? "none" : sbp(n) ? (n->registered ? "dial tone" : "registering") : "no switchboard");
	mapped[0] = 0;
	if (n->pmp.port && n->pmp.have_ip)
		snprintf(mapped, sizeof mapped, "%u.%u.%u.%u:%u", n->pmp.ip[0], n->pmp.ip[1], n->pmp.ip[2], n->pmp.ip[3], n->pmp.port);
	if (n->have_refl)
		snprintf(refl, sizeof refl, "%u.%u.%u.%u:%u", n->refl.ip[0], n->refl.ip[1], n->refl.ip[2], n->refl.ip[3], n->refl.port);
	len = LW_SN(o, cap,
		"{\"node\":\"up\",\"key_id\":\"%s\",\"number\":\"%s\",\"full\":\"%s\",\"name\":\"%s\",\"listed\":%s,\"switchboard\":\"%s\",\"reflexive\":\"%s\",\"nat\":\"%s\",\"mapped\":\"%s\",\"call\":\"%s\","
		"\"uptime\":%d,\"port\":\"%s:%s\",\"macs\":%d,"
		"\"local_rx\":%llu,\"local_tx\":%llu,\"flood\":%llu,\"drop_garbage\":%llu,\"drop_noroute\":%llu,\"frames_split\":%llu,\"frames_joined\":%llu,\"ctl_split\":%llu,\"hs_replay\":%llu,\"hs_crossed\":%llu,\"drop_flood\":%llu,\"arp_answered\":%llu,\"dhcp_conflicts\":%llu,\"dhcp_guarded\":%llu,\"drop_ctrl\":%llu,\"drop_echo\":%llu,\"drop_claim\":%llu,\"drop_standby\":%llu,\"resegmented\":%llu,\"drop_oversize\":%llu,\"cand_skipped\":%llu,\"version\":\"%s\",\"underlay\":\"%s\",\"underlay_state\":\"%s\",\"tied\":\"%s\",\"sb_quiet\":%d,\"sb_host\":\"%s\",\"jack_nets\":%d,\"site\":\"%s\",\"site_members\":%d,\"site_synced\":%d,\"hs_shed\":%llu,\"cookies_sent\":%llu,\"hs_nocookie\":%llu,\"hs_badmac2\":%llu,\"cookies_got\":%llu,\"registrations\":%llu,\"sb_rekeys\":%llu,\"switchboard_offers\":[%s],\"switchboard_codes\":[%s],\"relay\":{\"routes\":%d,\"forwarded\":%llu,\"dropped\":%llu,\"offer\":%s},\"peers\":[",
		kid, num, fullnum, nm, n->cfg.listed ? "true" : "false", sbs, refl, n->nat == 1 ? "easy" : n->nat == 2 ? "strict" : "unknown", mapped, cs, (int)(n->now - n->started), n->cfg.port_kind, n->cfg.port_arg, sw_count(n),
		(unsigned long long)n->local_rx, (unsigned long long)n->local_tx, (unsigned long long)n->flood,
		(unsigned long long)n->drop_garbage, (unsigned long long)n->drop_noroute,
		(unsigned long long)n->frames_split, (unsigned long long)n->frames_joined, (unsigned long long)n->ctl_split, (unsigned long long)n->hs_replay, (unsigned long long)n->hs_crossed, (unsigned long long)n->drop_flood,
		(unsigned long long)n->arp_answered, (unsigned long long)n->dhcp_conflicts, (unsigned long long)n->dhcp_guarded, (unsigned long long)n->drop_ctrl, (unsigned long long)n->drop_echo, (unsigned long long)n->drop_claim, (unsigned long long)n->drop_standby, (unsigned long long)n->resegmented, (unsigned long long)n->drop_oversize, (unsigned long long)n->cand_skipped, LW_VERSION, n->uudp >= 0 ? n->uudev : "", n->uudp >= 0 ? "open" : n->uudp == -2 ? "failed" : "unused", n->tie, n->sb_quiet ? (int)(n->now - n->sb_quiet) : 0, n->sb_quiet_host == 3 ? "large-lost" : n->sb_quiet_host == 2 ? "answers" : n->sb_quiet_host == 1 ? "silent" : "", n->njnet, site_role(n), site_members(n), n->site_sync_n,
		(unsigned long long)n->hs_shed, (unsigned long long)n->cookies_sent, (unsigned long long)n->hs_nocookie, (unsigned long long)n->hs_badmac2, (unsigned long long)n->cookies_got, (unsigned long long)n->reg_count,
		(unsigned long long)(n->sb >= 0 ? n->peers[n->sb].rekeys : 0),
		(n->sb_caps & CAPS_CALLERID) && (n->sb_caps & CAPS_DIRECTORY) ? "\"caller-id\",\"directory\"" : (n->sb_caps & CAPS_CALLERID) ? "\"caller-id\"" : (n->sb_caps & CAPS_DIRECTORY) ? "\"directory\"" : "",
		codes_json,
		relay_live(n), (unsigned long long)n->relay_fwd, (unsigned long long)n->relay_drop, relay_offered(n) ? "true" : "false");
	for (i = 0; i < n->maxpeers && len < (int)cap - 700; i++) {
		lw_peer *p = &n->peers[i];
		char f[16] = "";

		if (!p->used || p->is_sb)
			continue;
		if (p->number[0])
			fmt_number(f, p->number);
		lw_hex(kid, p->key_id, 32);
		addr_str(&p->ep, ep, sizeof ep);
		len += snprintf(o + len, cap - (size_t)len,
			"%s{\"key_id\":\"%s\",\"number\":\"%s\",\"state\":\"%s\",\"path\":\"%s\",\"ep\":\"%s\",\"age\":%d,"
			"\"rx_frames\":%llu,\"tx_frames\":%llu,\"rx_bytes\":%llu,\"tx_bytes\":%llu,\"rekeys\":%llu,\"drop_auth\":%llu,\"drop_replay\":%llu,\"phrase\":\"%s\",\"sas\":\"%s\",\"mesh\":%s,\"exit\":%s,\"site\":\"%s\",\"linked\":%s}",
			any ? "," : "", kid, f, sess_state(p), p->relayed ? "relay" : "direct", ep,
			p->cur.valid ? (int)(n->now - p->cur.born) : -1,
			(unsigned long long)p->rx_frames, (unsigned long long)p->tx_frames,
			(unsigned long long)p->rx_bytes, (unsigned long long)p->tx_bytes,
			(unsigned long long)p->rekeys, (unsigned long long)p->drop_auth,
			(unsigned long long)p->drop_replay, p->sas.mode == 1 && p->sas.state == 1 ? p->sas.words : "",
			p->sas.mode == 1 ? (p->sas.state == 1 ? "agreed" : "pending") : "none",	/* "none": a peer named by its bundle, with no switchboard call (docs/adr/0057) */
			peer_mesh(n, p) ? "true" : "false",
			p->exit_seen > 0 && n->now - p->exit_seen <= EXIT_STALE ? "true" : "false",
			p->site_role && n->now - p->site_seen <= 15.0 ? (p->site_role == 1 ? "active" : "standby") : "",
			p->linked ? "true" : "false");
		any = 1;
	}
	len = lw_app(o, cap, len, "],\"calls\":[");
	any = 0;
	for (i = 0; i < n->ncalls && len < (int)cap - 400; i++) {
		static const char *const SN[] = { "idle", "dialing", "ringing", "punching", "connecting", "up" };
		const lw_call *k = &n->calls[i];
		char f[16], hx[17], ph[64] = "", cn[2 * LW_NAME_MAX + 8];

		if (k->state == CALL_IDLE)
			continue;
		fmt_number(f, k->number);
		lw_hex(hx, k->id, 8);
		json_esc(cn, sizeof cn, k->name);
		len = lw_app(o, cap, len, "%s{\"call\":\"%s\",\"number\":\"%s\",\"state\":\"%s\",\"we_called\":%s,\"mesh\":%s,\"name\":\"%s\"}",
				any ? "," : "", hx, f, SN[k->state], k->we_caller ? "true" : "false", k->auto_ ? "true" : "false", cn);
		any = 1;
	}
	len = lw_app(o, cap, len, "],\"sandbox\":");
	len += sandbox_value(n, o + len, cap - (size_t)len);
	len = lw_app(o, cap, len, ",\"road\":");
	len += road_value(n, o + len, cap - (size_t)len);
	len = lw_app(o, cap, len, ",\"exit\":");
	len += exit_value(n, o + len, cap - (size_t)len);
	len = lw_app(o, cap, len, ",\"line\":");
	{
		int l = line_value(n, o + len, cap - (size_t)len);

		len += l;
	}
	len = lw_app(o, cap, len, "}\n");
	return len;
}
/* `longwire natprobe` (ADR 0115): from one UDP socket, an ECHO to the switchboard's main port and one to its echo port, and the two
 * answers compared. The same mapped port from both means this network's NAT keeps one mapping for a socket whatever the destination
 * (easy: hole punching works); a different one means a new mapping for each destination (strict). No identity, no session, no
 * registration and no number: the two ports answer anyone, within the echo budget. Retried every half second until `wait` is over. */
int lw_natprobe(const char *host, int port, double wait, char *out, size_t cap)
{
	struct addrinfo hint, *res = 0;
	struct sockaddr_in sw[2];
	uint8_t q[2][40], in[64];
	char m[2][32] = { "", "" }, ps[8];
	double t0 = lw_now(), next = 0;
	int fd, got[2] = { 0, 0 }, k;
	uint32_t ip[2] = { 0, 0 };
	uint16_t pt[2] = { 0, 0 };

	memset(&hint, 0, sizeof hint);
	hint.ai_family = AF_INET;
	hint.ai_socktype = SOCK_DGRAM;
	snprintf(ps, sizeof ps, "%d", port);
	if (port < 1 || port > 65535 || getaddrinfo(host, ps, &hint, &res) || !res)
		return -1;
	memcpy(&sw[0], res->ai_addr, sizeof sw[0]);
	freeaddrinfo(res);
	sw[1] = sw[0];
	sw[1].sin_port = htons((uint16_t)echo_port_of(port));
	if ((fd = socket(AF_INET, SOCK_DGRAM | SOCK_CLOEXEC | SOCK_NONBLOCK, 0)) < 0)
		return -1;
	for (k = 0; k < 2; k++) {
		memset(q[k], 0, sizeof q[k]);
		q[k][0] = T_ECHO;
		lw_rand(q[k] + 1, 8);
	}
	while (lw_now() - t0 < wait && !(got[0] && got[1])) {
		struct pollfd pf = { fd, POLLIN, 0 };

		if (lw_now() >= next) {
			for (k = 0; k < 2; k++)
				if (!got[k])
					sendto(fd, q[k], sizeof q[k], 0, (struct sockaddr *)&sw[k], sizeof sw[k]);
			next = lw_now() + 0.5;
		}
		if (poll(&pf, 1, 100) > 0) {
			struct sockaddr_in a;
			socklen_t al = sizeof a;
			ssize_t r = recvfrom(fd, in, sizeof in, 0, (struct sockaddr *)&a, &al);

			for (k = 0; k < 2 && r == 15; k++)
				if (!got[k] && in[0] == T_ECHO && !memcmp(in + 1, q[k] + 1, 8) && a.sin_addr.s_addr == sw[k].sin_addr.s_addr) {
					got[k] = 1;
					memcpy(&ip[k], in + 9, 4);
					pt[k] = get16(in + 13);
					inet_ntop(AF_INET, &ip[k], m[k], 20);
					snprintf(m[k] + strlen(m[k]), sizeof m[k] - strlen(m[k]), ":%u", (unsigned)pt[k]);
				}
		}
	}
	close(fd);
	LW_SN(out, cap, "{\"main\":\"%s\",\"echo\":\"%s\",\"nat\":\"%s\"}", m[0], m[1],
	      !(got[0] && got[1]) ? "unknown" : (ip[0] == ip[1] && pt[0] == pt[1]) ? "easy" : "strict");
	return 0;
}
