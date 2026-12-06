/* SPDX-License-Identifier: GPL-3.0-or-later
 *
 * longwire engine API. Plain C99; never includes hibr.h, so the same code
 * can later sit behind JNI. The hibr module (module/longwire.c) is the only
 * caller today.
 */
#ifndef LW_H
#define LW_H

#include <stddef.h>
#include <stdint.h>

#define LW_MLKEM_PK 1184
#define LW_MLKEM_SK 2400
#define LW_MLKEM_CT 1088
#define LW_BUNDLE   1249		/* 0x01 | x25519 32 | mlkem 1184 | ed25519 32 */
#define LW_MAXPEERS 16

typedef struct lw_id {
	uint8_t seed[32];
	uint8_t x_sk[32];
	uint8_t kem_sk[LW_MLKEM_SK];
	uint8_t ed_sk[64];
	uint8_t bundle[LW_BUNDLE];
	uint8_t key_id[32];
} lw_id;

typedef struct lw_peercfg {
	char bundle_path[256];
	char endpoint[128];		/* "host:port", empty = wait for them */
} lw_peercfg;

typedef struct lw_never {
	int     kind;			/* 1 a key id, 2 an address with a prefix */
	int     fam, bits;		/* (an address) 4 or 6, and how many bits of it count */
	uint8_t kid[32], net[16];
} lw_never;

typedef struct lw_cfg {
	char seed_path[256];
	uint8_t seed_mem[32];		/* the seed handed in by the program that embeds the engine (a phone keeps it in the system's keystore): used when has_seed_mem, and no seed file is read or made (ADR 0091) */
	int  has_seed_mem;
	char ctl_path[256];
	int  ctl_group;			/* 1: the control socket belongs to group ctl_gid and is mode 0660 (docs/adr/0032) */
	unsigned ctl_gid;
	char log_path[256];
	char port_kind[16];		/* "splice" | "jack" | "sock" | "none" */
	char port_arg[256];		/* NIC name | tap name | "mypath:peerpath" */
	char listen[64];		/* "port" or "addr:port" */
	int  rekey_after;		/* seconds, default 120 */
	int  sb_rekey;			/* seconds, default 600: the rekey interval of switchboard sessions */
	int  keepalive;			/* seconds, default 25 */
	int  mtu;			/* port MTU, default 1400 */
	int  npeers;
	lw_peercfg peers[LW_MAXPEERS];
	/* M1: calls and the switchboard */
	int  role;			/* 0 node, 1 switchboard */
	char switchboard[256];		/* "host:port/KEYID" (64 hex or lw1...), nodes only */
	char state_dir[256];		/* pins ("known"), switchboard registry */
	uint8_t authority[32];		/* found a line managed by this operator key (all zero: an ordinary line) */
	int  has_authority;
	uint8_t admit[145];		/* an operator-signed admit to present before this node is on any line */
	int  has_admit;
	int  no_site_info;		/* do not tell the switchboard which boxes share this segment and which is active (docs/adr/0086) */
	int  dhcp_guard;		/* what the line may say to this node's own side (docs/adr/0080): 0 by the port (a splice, a jack, a phone: on; a socket port: off), 1 on, 2 off */
	int  n_dhcp;
	uint8_t dhcp_servers[8][32];	/* members that may answer DHCP, and advertise routers, besides the ones this node asked for */
	int  answer;			/* 0: rings are left to the script. 1: no script is there (a phone): a ring from a member of our line is answered at once, and any other refused (docs/adr/0076) */
	int  leaf;			/* a node that keeps sessions only with the numbers it was asked to be joined to (a phone): it does not dial the rest of its line and refuses a ring from one it did not ask for (docs/BACKLOG.md LW-3) */
	int  embedded;			/* the engine runs inside another program (a phone's app): it closes none of that program's descriptors, takes no signals and puts no system call filter on a process that is not its own (docs/adr/0076) */
	int  no_nat_pmp;		/* do not ask the router for a port mapping */
	char underlay[32];		/* the network device to reach the world by when the jack has the other end's network ("": the default route's) */
	int  everything;		/* everything goes through the line (docs/adr/0045): tie every socket of ours to the real device */
	int  exit_share;		/* this node shares its machine's internet with its members (docs/adr/0056) */
	int  has_exit_mac;		/* ... through this MAC rather than the jack's own (a site whose router is the way out) */
	unsigned char exit_mac[6];
	int  use_exit;			/* send what goes to the exit gateway to a member that shares its internet */
	char exit_through[16];		/* ... this one (nine digits), if it offers; "" the only one, or the lowest number */
	char routes_file[64];		/* the kernel's routes ("": /proc/net/route); a test points it elsewhere */
	int  strikes, strike_window, ban_for, ban_max, net_keys, net_for, ban_ceiling;	/* switchboard: strikes and bans (docs/adr/0043); strikes 0: off */
	int  n_never;
	lw_never never[16];		/* never struck: a key id or an address with a prefix */
	int  cand_loopback;		/* offer 127.x as a candidate: tests and same-host use */
	int  policy_script;		/* switchboard: wait for the script's verdicts */
	int  maxpeers;			/* default 32 (switchboard: 1024) */
	char token[64];			/* presented when registering */
	char registry[200];		/* switchboard: HOST:PORT/KEY of the registry of switchboard codes, or "none" */
	char public_switchboard[100];	/* registry: the key (lw1... or hex) of the switchboard that is given the code 1 */
	int  max_numbers;		/* switchboard: how many numbers it will give out (default 100000) */
	long release_after;		/* seconds a number may go unheard before it is released (default one year), and held back after */
	int  issue_codes;		/* this switchboard is a registry: it assigns codes to switchboards */
	char name[40];			/* the name this node announces to those it calls; none if empty */
	int  listed;			/* list that name in the switchboard's directory */
	int  no_caller_id, no_directory;	/* switchboard: refuse to carry names / answer lookups */
	int  relay;			/* relay for line members: 0 only when publicly reachable (auto), 1 always, 2 never */
	int  direct_retry;		/* seconds between tries for a direct path to a relayed member (default 60) */
	char site_key_path[256];	/* splice: shared secret of the boxes on one LAN segment (hex), enables site groups */
} lw_cfg;

typedef struct lw_node lw_node;

/* base32 of a key id: the "full number" (lw1...), docs/CRYPTO.md §2 */
void lw_address(char out[60], const uint8_t key_id[32]);
void lw_nth_code(unsigned long k, char out[10]);			/* the k-th assigned switchboard code of the plan (ADR 0024) */
void lw_operator_admit(const lw_id *op, const uint8_t line_id[8], const uint8_t kid[32], unsigned days, uint8_t out[145]);	/* good for `days` (docs/adr/0065) */
void lw_operator_roll(const lw_id *op, const uint8_t line_id[8], uint8_t out[112]);
void lw_operator_evict(const lw_id *op, const uint8_t line_id[8], const uint8_t kid[32], uint8_t out[144]);
void lw_operator_pub(const lw_id *op, uint8_t out[32]);
int  lw_address_parse(const char *s, uint8_t key_id[32]);	/* lw1... or 64 hex; 0 = ok */
int  lw_natprobe(const char *host, int port, double wait, char *out, size_t cap);	/* the NAT's mapping, asked of a switchboard's two ports from one socket (ADR 0115): JSON in out; 0 = asked, -1 = no address */

/* identity */
int  lw_id_load(lw_id *id, const char *seed_path, int create);
void lw_id_derive(lw_id *id);
void lw_seed_words(char *out, size_t cap, const uint8_t seed[32]);	/* 33 words: 32 and a checksum */
int  lw_seed_parse(const char *text, uint8_t seed[32]);		/* 0 ok, -1 bad words, -2 bad checksum */
void lw_hex(char *out, const uint8_t *in, size_t n);
/* A node: open does everything that needs privilege (sockets, port, ctl
 * socket); serve is the event loop and runs until stopped. */
lw_node *lw_node_open(const lw_cfg *cfg, char *err, size_t errn);
int  lw_node_serve(lw_node *n);
void lw_node_release(lw_node *n);	/* close fds in a process that won't serve */
int  lw_resolver_start(void);		/* the name looker-up, a process of its own made before any key is loaded: its socket's end for the node, -1 on failure (docs/adr/0117) */
void lw_node_resolver(lw_node *n, int fd);	/* give the node that end */
/* After the node is open and its capabilities are gone, in the worker: confine the files it can reach (Landlock) and the system calls it can make
 * (seccomp), for the rest of its life (docs/adr/0062). What a kernel cannot do it says in the status; 0 ok, -1 with err set: do not run. */
int  lw_sandbox(lw_node *n, char *err, size_t errn);
/* Clear every capability set (effective, permitted, inheritable, ambient). */
int  lw_caps_drop(void);

#endif
