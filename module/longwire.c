/* SPDX-License-Identifier: GPL-3.0-or-later
 *
 * longwire.so -- the hibr module. One builtin, `lw`, and the
 * /dev/longwire/events scheme. The engine does the work in a forked worker
 * process; everything here is argument parsing and glue.
 * See docs/ARCHITECTURE.md §7.
 */
#define _GNU_SOURCE
#include "hibr.h"
#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <grp.h>
#include <poll.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/un.h>
#include <sys/wait.h>
#include <unistd.h>
#include "../engine/lw.h"

#ifndef LW_VERSION
#define LW_VERSION "0.5.85"
#endif

static void default_sock(char *out, size_t n)
{
	const char *e = getenv("LW_SOCK"), *h = getenv("HOME");

	if (e && *e)
		snprintf(out, n, "%s", e);
	else
		snprintf(out, n, "%s/.longwire/ctl", h ? h : ".");
}

static int ctl_connect(const char *sock)
{
	struct sockaddr_un a;
	int fd = socket(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0);

	memset(&a, 0, sizeof a);
	a.sun_family = AF_UNIX;
	snprintf(a.sun_path, sizeof a.sun_path, "%s", sock);
	if (fd < 0 || connect(fd, (struct sockaddr *)&a, sizeof a) < 0) {
		if (fd >= 0)
			close(fd);
		return -1;
	}
	return fd;
}

/* One request/reply on the control socket; the reply lands in $RET. With
 * `fail_on_error`, a {"error":...} reply becomes a failed command whose
 * message is in $ERRMSG. */
static int ask(sh *s, const char *sock, const char *req, int fail_on_error)
{
	char buf[8192];
	struct pollfd pf;
	ssize_t r;
	int fd = ctl_connect(sock), len = 0;

	if (fd < 0) {
		hibr_fail(s, "lw: no node is running (control socket)");
		return HIBR_FAIL;
	}
	(void)!write(fd, req, strlen(req));
	pf.fd = fd;
	pf.events = POLLIN;
	while (len < (int)sizeof buf - 1 && poll(&pf, 1, 2000) > 0 && (r = read(fd, buf + len, sizeof buf - 1 - (size_t)len)) > 0)
		len += (int)r;
	close(fd);
	buf[len] = 0;
	while (len && (buf[len - 1] == '\n'))
		buf[--len] = 0;
	if (fail_on_error && !strncmp(buf, "{\"error\":\"", 10)) {
		char *e = buf + 10, *q = strchr(e, '"');

		if (q)
			*q = 0;
		hibr_fail(s, e);
		return HIBR_FAIL;
	}
	hibr_ret(s, buf);
	if (!s->bind)
		printf("%s\n", buf);
	return HIBR_OK;
}

/* --never-ban: a key id (64 hex digits), or an address with a prefix: 192.0.2.0/24, 2001:db8::/32. */
static int never_parse(const char *v, lw_never *w)
{
	char a[64];
	const char *sl = strchr(v, '/');
	size_t al;

	memset(w, 0, sizeof *w);
	if (strlen(v) == 64) {
		size_t i;

		for (i = 0; i < 32; i++) {
			unsigned x;
			char h[3] = { v[2 * i], v[2 * i + 1], 0 };
			char *e;

			x = (unsigned)strtoul(h, &e, 16);
			if (*e)
				return -1;
			w->kid[i] = (uint8_t)x;
		}
		w->kind = 1;
		return 0;
	}
	if (!sl)
		return -1;
	al = (size_t)(sl - v);
	if (al == 0 || al >= sizeof a)
		return -1;
	memcpy(a, v, al);
	a[al] = 0;
	w->bits = atoi(sl + 1);
	if (inet_pton(AF_INET, a, w->net) == 1 && w->bits >= 0 && w->bits <= 32) {
		w->kind = 2;
		w->fam = 4;
		return 0;
	}
	if (inet_pton(AF_INET6, a, w->net) == 1 && w->bits >= 0 && w->bits <= 128) {
		w->kind = 2;
		w->fam = 6;
		return 0;
	}
	return -1;
}

static int usage(sh *s)
{
	hibr_fail(s, "usage: lw start|stop|status|dial|pickup|reject|hangup|unpin|evict|peers|key|sb|version ...  (see docs/CLI.md)");
	return HIBR_FAIL;
}

static int unhex(const char *h, uint8_t *out, size_t n)
{
	size_t i;

	for (i = 0; i < n; i++) {
		unsigned v;

		if (sscanf(h + 2 * i, "%2x", &v) != 1)
			return -1;
		out[i] = (uint8_t)v;
	}
	return 0;
}

/* The operator signs on a machine that runs no node: `key authority|admit|evict|roll OPERATORSEED [LINEID [KEYID [DAYS]]]` (docs/adr/0065). */
static int do_operator(sh *s, int ac, char **av)
{
	lw_id *op = calloc(1, sizeof *op);
	uint8_t line[8], kid[32], blob[145], pub[32];
	char hex[2 * 145 + 1];
	int rc = HIBR_FAIL, ad = !strcmp(av[2], "admit"), rl = !strcmp(av[2], "roll");
	unsigned days = 0;

	if (lw_id_load(op, av[3], 0)) {
		hibr_fail(s, "lw key: cannot read the operator's seed");
		goto out;
	}
	if (!strcmp(av[2], "authority")) {
		lw_operator_pub(op, pub);
		lw_hex(hex, pub, 32);
	} else if (rl) {
		if (ac < 5 || strlen(av[4]) != 16 || unhex(av[4], line, 8)) {
			hibr_fail(s, "usage: lw key roll OPERATORSEED LINEID(16 hex)");
			goto out;
		}
		lw_operator_roll(op, line, blob);
		lw_hex(hex, blob, 112);
	} else {
		if (ac < 6 || strlen(av[4]) != 16 || unhex(av[4], line, 8) || lw_address_parse(av[5], kid) || (ad && ac > 6 && (sscanf(av[6], "%u", &days) != 1 || days < 1 || days > 400))) {
			hibr_fail(s, "usage: lw key admit|evict OPERATORSEED LINEID(16 hex) KEYID(hex or lw1...) [DAYS(1-400, default 90; admit only)]");
			goto out;
		}
		if (ad) {
			lw_operator_admit(op, line, kid, days, blob);
			lw_hex(hex, blob, 145);
		} else {
			lw_operator_evict(op, line, kid, blob);
			lw_hex(hex, blob, 144);
		}
	}
	hibr_ret(s, hex);
	if (!s->bind)
		printf("%s\n", hex);
	rc = HIBR_OK;
out:
	explicit_bzero(op, sizeof *op);
	free(op);
	return rc;
}

static int do_key(sh *s, int ac, char **av)
{
	lw_id *id = calloc(1, sizeof *id);
	char *hex = malloc(LW_BUNDLE * 2 + 1);
	char addr[60];
	int rc = HIBR_FAIL;

	if (ac >= 4 && (!strcmp(av[2], "authority") || !strcmp(av[2], "admit") || !strcmp(av[2], "evict") || !strcmp(av[2], "roll"))) {
		free(id);
		free(hex);
		return do_operator(s, ac, av);
	}
	if (ac >= 4 && !strcmp(av[2], "export")) {	/* the words go to the terminal only, never into a variable */
		char words[600];

		if (lw_id_load(id, av[3], 0)) {
			hibr_fail(s, "lw key export: cannot read seed");
			goto out;
		}
		lw_seed_words(words, sizeof words, id->seed);
		printf("%s\n", words);
		explicit_bzero(words, sizeof words);
		rc = HIBR_OK;
		goto out;
	}
	if (ac >= 4 && !strcmp(av[2], "import")) {	/* the words come on standard input, not on a command line */
		char text[1024];
		ssize_t r = read(0, text, sizeof text - 1);
		int fd, k;

		if (r <= 0) {
			hibr_fail(s, "lw key import: give the words on standard input");
			goto out;
		}
		text[r] = 0;
		k = lw_seed_parse(text, id->seed);
		explicit_bzero(text, sizeof text);
		if (k) {
			hibr_fail(s, k == -2 ? "lw key import: the checksum word does not match: a word is wrong or out of order"
					     : "lw key import: expected 33 words from the list");
			goto out;
		}
		fd = open(av[3], O_WRONLY | O_CREAT | O_EXCL | O_CLOEXEC, 0600);
		if (fd < 0 || write(fd, id->seed, 32) != 32) {
			hibr_fail(s, errno == EEXIST ? "lw key import: this node already has an identity (move the seed file away first)"
						      : "lw key import: cannot write the seed file");
			if (fd >= 0) {
				close(fd);
				unlink(av[3]);
			}
			goto out;
		}
		close(fd);
		rc = HIBR_OK;
		goto out;
	}
	if (ac < 4 || (strcmp(av[2], "id") && strcmp(av[2], "bundle") && strcmp(av[2], "new") && strcmp(av[2], "address"))) {
		hibr_fail(s, "usage: lw key new|id|address|bundle|export|import|authority|admit|evict SEEDFILE");
		goto out;
	}
	if (lw_id_load(id, av[3], !strcmp(av[2], "new"))) {
		hibr_fail(s, "lw key: cannot read seed (use `lw key new SEEDFILE` to create one)");
		goto out;
	}
	if (!strcmp(av[2], "bundle"))
		lw_hex(hex, id->bundle, LW_BUNDLE);
	else if (!strcmp(av[2], "address")) {
		lw_address(addr, id->key_id);
		snprintf(hex, 70, "%s", addr);
	} else
		lw_hex(hex, id->key_id, 32);
	hibr_ret(s, hex);
	if (!s->bind)
		printf("%s\n", hex);
	rc = HIBR_OK;
out:
	if (id)
		explicit_bzero(id, sizeof *id);
	free(id);
	free(hex);
	return rc;
}

static int do_start(sh *s, int ac, char **av, int role)
{
	lw_cfg *c = calloc(1, sizeof *c);
	char err[300] = "", sockdef[256], msg[200];
	lw_node *n;
	pid_t pid;
	int i, rsv, rc = HIBR_FAIL;

	snprintf(c->listen, sizeof c->listen, "0");
	default_sock(sockdef, sizeof sockdef);
	snprintf(c->ctl_path, sizeof c->ctl_path, "%s", sockdef);
	{
		const char *h = getenv("HOME");

		snprintf(c->seed_path, sizeof c->seed_path, "%s/.longwire/seed", h ? h : ".");
	}
	c->role = role;
	if (role) {
		snprintf(c->port_kind, sizeof c->port_kind, "none");
		c->strikes = 10;			/* strikes and bans: on, with these defaults (docs/adr/0043); 0 turns them off */
		c->strike_window = 600;
		c->ban_for = 900;
		c->ban_max = 86400;
		c->net_keys = 5;
		c->net_for = 900;
		c->ban_ceiling = 1000;
	}
	for (i = 2; i < ac; i++) {
		const char *a = av[i], *v = i + 1 < ac ? av[i + 1] : 0;

		if (!strcmp(a, "--everything")) {
			c->everything = 1;
			continue;
		}
		if (!strcmp(a, "--exit") && !role) {		/* share this machine's internet with the line (docs/adr/0056) */
			c->exit_share = 1;
			continue;
		}
		if (!strcmp(a, "--use-exit") && !role) {	/* send what goes to the exit gateway to a member that shares */
			c->use_exit = 1;
			continue;
		}
		if (!strcmp(a, "--cand-loopback")) {
			c->cand_loopback = 1;
			continue;
		}
		if (!strcmp(a, "--listed") && !role) {
			c->listed = 1;
			continue;
		}
		if (!strcmp(a, "--issue-codes") && role) {
			c->issue_codes = 1;
			continue;
		}
		if (!v) {
			snprintf(msg, sizeof msg, "lw start: option %s needs a value", a);
			hibr_fail(s, msg);
			goto out;
		}
		i++;
		if (!strcmp(a, "--jack") && !role) {
			snprintf(c->port_kind, sizeof c->port_kind, "jack");
			snprintf(c->port_arg, sizeof c->port_arg, "%s", v);
		} else if (!strcmp(a, "--splice") && !role) {
			snprintf(c->port_kind, sizeof c->port_kind, "splice");
			snprintf(c->port_arg, sizeof c->port_arg, "%s", v);
		} else if (!strcmp(a, "--site-key") && !role)
			snprintf(c->site_key_path, sizeof c->site_key_path, "%s", v);
		else if (!strcmp(a, "--sock-port") && !role) {
			snprintf(c->port_kind, sizeof c->port_kind, "sock");
			snprintf(c->port_arg, sizeof c->port_arg, "%s", v);
		} else if (!strcmp(a, "--listen"))
			snprintf(c->listen, sizeof c->listen, "%s", v);
		else if (!strcmp(a, "--seed"))
			snprintf(c->seed_path, sizeof c->seed_path, "%s", v);
		else if (!strcmp(a, "--sock"))
			snprintf(c->ctl_path, sizeof c->ctl_path, "%s", v);
		else if (!strcmp(a, "--group")) {		/* the control socket is this group's (ADR 0032) */
			struct group *g;
			char *end;
			unsigned long gid = strtoul(v, &end, 10);

			if (*v && !*end)		/* a number is a group id */
				c->ctl_gid = (unsigned)gid;
			else if ((g = getgrnam(v)))
				c->ctl_gid = (unsigned)g->gr_gid;
			else {
				snprintf(msg, sizeof msg, "lw start: no group called %s", v);
				hibr_fail(s, msg);
				goto out;
			}
			c->ctl_group = 1;
		}
		else if (!strcmp(a, "--state"))
			snprintf(c->state_dir, sizeof c->state_dir, "%s", v);
		else if (!strcmp(a, "--switchboard") && !role)
			snprintf(c->switchboard, sizeof c->switchboard, "%s", v);
		else if (!strcmp(a, "--name") && !role)
			snprintf(c->name, sizeof c->name, "%s", v);
		else if (!strcmp(a, "--registry") && role)
			snprintf(c->registry, sizeof c->registry, "%s", v);
		else if (!strcmp(a, "--public-switchboard") && role)
			snprintf(c->public_switchboard, sizeof c->public_switchboard, "%s", v);
		else if (!strcmp(a, "--nat-pmp") && !role)
			c->no_nat_pmp = !strcmp(v, "off");
		else if (!strcmp(a, "--caller-id") && role)
			c->no_caller_id = !strcmp(v, "off");
		else if (!strcmp(a, "--directory") && role)
			c->no_directory = !strcmp(v, "off");
		else if (!strcmp(a, "--token"))
			snprintf(c->token, sizeof c->token, "%s", v);
		else if (!strcmp(a, "--policy") && role)
			c->policy_script = !strcmp(v, "script");
		else if (!strcmp(a, "--maxpeers"))
			c->maxpeers = atoi(v);
		else if (!strcmp(a, "--release-after") && role)
			c->release_after = atol(v);
		else if (!strcmp(a, "--max-numbers") && role)
			c->max_numbers = atoi(v);
		else if (!strcmp(a, "--strikes") && role)
			c->strikes = atoi(v);
		else if (!strcmp(a, "--strike-window") && role)
			c->strike_window = atoi(v);
		else if (!strcmp(a, "--ban-for") && role)
			c->ban_for = atoi(v);
		else if (!strcmp(a, "--ban-max") && role)
			c->ban_max = atoi(v);
		else if (!strcmp(a, "--net-ban-keys") && role)
			c->net_keys = atoi(v);
		else if (!strcmp(a, "--net-ban-for") && role)
			c->net_for = atoi(v);
		else if (!strcmp(a, "--ban-ceiling") && role)
			c->ban_ceiling = atoi(v);
		else if (!strcmp(a, "--never-ban") && role) {
			if (c->n_never >= 16 || never_parse(v, &c->never[c->n_never])) {
				hibr_fail(s, "lw start: --never-ban wants a key id (64 hex digits) or an address with a prefix (192.0.2.0/24, 2001:db8::/32); at most 16");
				goto out;
			}
			c->n_never++;
		}
		else if (!strcmp(a, "--leaf") && !role) {
			if (!strcmp(v, "on"))
				c->leaf = 1;
			else if (!strcmp(v, "off"))
				c->leaf = 0;
			else {
				hibr_fail(s, "lw start: --leaf wants on or off");
				goto out;
			}
		}
		else if (!strcmp(a, "--site-info") && !role) {
			if (!strcmp(v, "on"))
				c->no_site_info = 0;
			else if (!strcmp(v, "off"))
				c->no_site_info = 1;
			else {
				hibr_fail(s, "lw start: --site-info wants on or off");
				goto out;
			}
		}
		else if (!strcmp(a, "--dhcp-guard") && !role) {
			if (!strcmp(v, "auto"))
				c->dhcp_guard = 0;
			else if (!strcmp(v, "on"))
				c->dhcp_guard = 1;
			else if (!strcmp(v, "off"))
				c->dhcp_guard = 2;
			else {
				hibr_fail(s, "lw start: --dhcp-guard wants auto, on or off");
				goto out;
			}
		}
		else if (!strcmp(a, "--dhcp-server") && !role) {
			uint8_t kid[32];

			if (c->n_dhcp >= 8 || lw_address_parse(v, kid)) {
				hibr_fail(s, "lw start: --dhcp-server wants a member's full address (lw1...) or key id (64 hex digits); at most 8");
				goto out;
			}
			memcpy(c->dhcp_servers[c->n_dhcp++], kid, 32);
		}
		else if (!strcmp(a, "--authority") && !role) {
			if (strlen(v) != 64 || unhex(v, c->authority, 32)) {
				hibr_fail(s, "lw start: --authority wants the operator's public key (64 hex digits)");
				goto out;
			}
			c->has_authority = 1;
		} else if (!strcmp(a, "--admit") && !role) {
			if (strlen(v) != 2 * sizeof c->admit || unhex(v, c->admit, sizeof c->admit)) {
				hibr_fail(s, "lw start: --admit wants an admit from the operator (290 hex digits)");
				goto out;
			}
			c->has_admit = 1;
		} else if (!strcmp(a, "--sb-rekey"))
			c->sb_rekey = atoi(v);
		else if (!strcmp(a, "--rekey"))
			c->rekey_after = atoi(v);
		else if (!strcmp(a, "--relay")) {
			if (!strcmp(v, "yes"))
				c->relay = 1;
			else if (!strcmp(v, "no"))
				c->relay = 2;
			else if (strcmp(v, "auto")) {
				hibr_fail(s, "lw start: --relay is yes, no or auto");
				goto out;
			}
		} else if (!strcmp(a, "--direct-retry"))
			c->direct_retry = atoi(v);
		else if (!strcmp(a, "--exit-mac") && !role) {	/* the way out is this machine on the spliced LAN, not the jack */
			unsigned m[6];
			int k;
			char tail;

			if (sscanf(v, "%2x:%2x:%2x:%2x:%2x:%2x%c", &m[0], &m[1], &m[2], &m[3], &m[4], &m[5], &tail) != 6 || strlen(v) != 17 || (m[0] & 1)) {
				hibr_fail(s, "lw start: --exit-mac wants a MAC address like 52:54:00:12:34:56");
				goto out;
			}
			for (k = 0; k < 6; k++)
				c->exit_mac[k] = (unsigned char)m[k];
			c->has_exit_mac = 1;
			c->exit_share = 1;
		} else if (!strcmp(a, "--exit-through") && !role) {	/* which member to use as the exit: a number */
			int k, d = 0;

			for (k = 0; v[k]; k++) {
				if (v[k] >= '0' && v[k] <= '9' && d < 9)
					c->exit_through[d++] = v[k];
				else if (v[k] != '-' || d == 0) {
					d = -1;
					break;
				}
			}
			if (d != 9) {
				hibr_fail(s, "lw start: --exit-through wants a number like 447-120-933");
				goto out;
			}
			c->exit_through[9] = 0;
			c->use_exit = 1;
		} else if (!strcmp(a, "--underlay")) {
			if (!v || strlen(v) >= sizeof c->underlay) {
				hibr_fail(s, "lw start: --underlay wants a network device name");
				goto out;
			}
			snprintf(c->underlay, sizeof c->underlay, "%s", v);
		} else if (!strcmp(a, "--keepalive"))
			c->keepalive = atoi(v);
		else if (!strcmp(a, "--peer") && !role) {
			char *at;

			if (c->npeers >= LW_MAXPEERS) {
				hibr_fail(s, "lw start: too many peers");
				goto out;
			}
			snprintf(c->peers[c->npeers].bundle_path, sizeof c->peers[0].bundle_path, "%s", v);
			if ((at = strchr(c->peers[c->npeers].bundle_path, '@'))) {
				*at = 0;
				snprintf(c->peers[c->npeers].endpoint, sizeof c->peers[0].endpoint, "%s", at + 1);
			}
			c->npeers++;
		} else {
			snprintf(msg, sizeof msg, "lw start: unknown option %s", a);
			hibr_fail(s, msg);
			goto out;
		}
	}
	if (!c->port_kind[0]) {
		hibr_fail(s, "lw start: need --splice NIC, --jack TAPNAME (or --sock-port LOCAL:PEER for tests)");
		goto out;
	}
	if (c->exit_share && c->use_exit) {
		hibr_fail(s, "lw start: a node that shares its internet (--exit) does not send its own through another (--use-exit)");
		goto out;
	}
	if (c->exit_share && !c->has_exit_mac && strcmp(c->port_kind, "jack")) {
		hibr_fail(s, "lw start: --exit shares through the jack; on a spliced LAN say which machine is the way out with --exit-mac");
		goto out;
	}
	{
		char dir[256], *sl;

		snprintf(dir, sizeof dir, "%s", c->seed_path);
		if ((sl = strrchr(dir, '/'))) {
			*sl = 0;
			mkdir(dir, 0700);
		}
		if (c->state_dir[0])
			mkdir(c->state_dir, 0700);
	}
	rsv = lw_resolver_start();		/* before any key is loaded: the process that looks the switchboard's name up again holds none (docs/adr/0117) */
	if (!(n = lw_node_open(c, err, sizeof err))) {
		if (rsv >= 0)
			close(rsv);
		hibr_fail(s, err);
		goto out;
	}
	lw_node_resolver(n, rsv);
	/* The port is open: nothing needs privilege again. Clear it in this
	 * process and (by inheritance) in the worker, before anything else runs. */
	if (lw_caps_drop()) {
		hibr_fail(s, "lw start: could not clear capabilities; refusing to run");
		lw_node_release(n);
		goto out;
	}
	fflush(0);
	pid = fork();
	if (pid < 0) {
		hibr_fail(s, "lw start: fork failed");
		lw_node_release(n);
		goto out;
	}
	if (pid == 0) {
		int fd;

		setsid();
		fd = open("/dev/null", O_RDWR);
		dup2(fd, 0);
		dup2(fd, 1);
		dup2(fd, 2);
		hibr_title2("lw-worker", role ? "longwire switchboard worker" : "longwire worker");
		_exit(lw_node_serve(n) ? 1 : 0);
	}
	lw_node_release(n);			/* the parent keeps no descriptors (the looker-up's socket too: it ends with the worker) */
	{
		char b[32];

		snprintf(b, sizeof b, "%d", (int)pid);
		hibr_ret(s, b);
		if (!s->bind)
			printf("%s\n", b);
	}
	rc = HIBR_OK;
out:
	free(c);
	return rc;
}

int m_lw(sh *s, int ac, char **av)
{
	char sock[256], req[400];
	int i;

	if (ac < 2)
		return usage(s);
	default_sock(sock, sizeof sock);
	for (i = 2; i + 1 < ac; i++)
		if (!strcmp(av[i], "--sock"))
			snprintf(sock, sizeof sock, "%s", av[i + 1]);
	if (!strcmp(av[1], "start"))
		return do_start(s, ac, av, 0);
	if (!strcmp(av[1], "sb") && ac >= 3) {
		if (!strcmp(av[2], "start"))
			return do_start(s, ac - 1, av + 1, 1);
		if (!strcmp(av[2], "reply") && ac >= 5) {	/* lw sb reply ID accept|refuse [ARG...] */
			int o = snprintf(req, sizeof req, "reply %s %s", av[3], av[4]);

			if (o > (int)sizeof req - 2)		/* snprintf says what it would have written: never more than the buffer holds */
				o = (int)sizeof req - 2;
			for (i = 5; i < ac && o < (int)sizeof req - 2; i++) {
				if (!strcmp(av[i], "--sock")) {
					i++;
					continue;
				}
				o += snprintf(req + o, sizeof req - (size_t)o, " %s", av[i]);
				if (o > (int)sizeof req - 2)
					o = (int)sizeof req - 2;
			}
			snprintf(req + o, sizeof req - (size_t)o, "\n");
			return ask(s, sock, req, 1);
		}
		if (!strcmp(av[2], "bans"))
			return ask(s, sock, "bans\n", 1);
		if (!strcmp(av[2], "release") && ac >= 4) {	/* lw sb release NUMBER: the operator releases a number now (ADR 0106) */
			snprintf(req, sizeof req, "release %s\n", av[3]);
			return ask(s, sock, req, 1);
		}
		if (!strcmp(av[2], "unban") && ac >= 4) {
			snprintf(req, sizeof req, "unban %s\n", av[3]);
			return ask(s, sock, req, 1);
		}
		if (!strcmp(av[2], "nodes")) {		/* lw sb nodes [FROM]: a page of the registry */
			snprintf(req, sizeof req, "nodes %d\n", ac >= 4 && strcmp(av[3], "--sock") ? atoi(av[3]) : 0);
			return ask(s, sock, req, 1);
		}
		return usage(s);
	}
	if (!strcmp(av[1], "status"))
		return ask(s, sock, "status\n", 0);
	if (!strcmp(av[1], "stop"))
		return ask(s, sock, "stop\n", 0);
	if ((!strcmp(av[1], "dial") || !strcmp(av[1], "unpin") || !strcmp(av[1], "who") || !strcmp(av[1], "lookup") || !strcmp(av[1], "evict") || !strcmp(av[1], "revoke") || !strcmp(av[1], "roll") || !strcmp(av[1], "admit")) && ac >= 3) {
		snprintf(req, sizeof req, "%s %s\n", av[1], av[2]);
		return ask(s, sock, req, 1);
	}
	if (!strcmp(av[1], "peers"))
		return ask(s, sock, "peers\n", 1);
	if (!strcmp(av[1], "pickup") || !strcmp(av[1], "reject") || !strcmp(av[1], "hangup")) {
		const char *arg = 0;			/* pickup and reject may name a call, hangup a number */

		for (i = 2; i < ac; i++) {
			if (!strcmp(av[i], "--sock")) {
				i++;
				continue;
			}
			arg = av[i];
			break;
		}
		if (arg)
			snprintf(req, sizeof req, "%s %s\n", av[1], arg);
		else
			snprintf(req, sizeof req, "%s\n", av[1]);
		return ask(s, sock, req, 1);
	}
	if (!strcmp(av[1], "key"))
		return do_key(s, ac, av);
	if (!strcmp(av[1], "natprobe") && ac >= 4) {	/* lw natprobe HOST PORT: this network's NAT, asked of a switchboard's two ports (ADR 0115) */
		char o[256];

		if (lw_natprobe(av[2], atoi(av[3]), 4.0, o, sizeof o) < 0)
		{
			hibr_fail(s, "lw: natprobe: no IPv4 address for that switchboard");
			return HIBR_FAIL;
		}
		hibr_ret(s, o);
		if (!s->bind)
			printf("%s\n", o);
		return HIBR_OK;
	}
	if (!strcmp(av[1], "version")) {		/* the engine installed here: the scripts compare it with themselves and with the running node */
		hibr_ret(s, LW_VERSION);
		if (!s->bind)
			printf("%s\n", LW_VERSION);
		return HIBR_OK;
	}
	if (!strcmp(av[1], "plan") && ac >= 3) {		/* the numbering plan, for tests and for operators planning ahead */
		char code[10];

		lw_nth_code(strtoul(av[2], 0, 10), code);
		hibr_ret(s, code);
		if (!s->bind)
			printf("%s\n", code);
		return HIBR_OK;
	}
	return usage(s);
}

/* /dev/longwire/events: a descriptor that yields the worker's events, one
 * JSON object per line. The worker's own sock is $LW_SOCK or ~/.longwire/ctl;
 * /dev/longwire/events@PATH names another worker's socket. */
static int events_open(sh *s, const char *rest)
{
	char sock[256];
	int fd;
	char c;

	if (strncmp(rest, "events", 6) || (rest[6] && rest[6] != '@')) {
		hibr_fail(s, "/dev/longwire/: only 'events' and 'events@SOCKET' exist");
		return -1;
	}
	if (rest[6] == '@' && rest[7] && strlen(rest + 7) < sizeof sock)
		strcpy(sock, rest + 7);			/* another worker's socket: a switchboard beside a node */
	else
		default_sock(sock, sizeof sock);
	if ((fd = ctl_connect(sock)) < 0) {
		hibr_fail(s, "/dev/longwire/events: no node is running");
		return -1;
	}
	if (write(fd, "watch\n", 6) != 6) {
		close(fd);
		return -1;
	}
	while (read(fd, &c, 1) == 1 && c != '\n')	/* the {"event":"watching"} acknowledgement */
		;
	return fd;
}

static int lw_ini(sh *s)
{
	return hibr_scheme(s, "longwire", events_open);
}

static void lw_fin(sh *s)
{
	hibr_unscheme(s, "longwire");
}

const hibr_bi lw_bi[] = { { "lw", m_lw, "longwire engine: start, stop, status, dial, pickup, key, sb" }, HIBR_BI_END };
HIBR_MODULE("longwire", LW_VERSION, "longwire L2 mesh VPN engine", lw_bi, lw_ini, lw_fin);
