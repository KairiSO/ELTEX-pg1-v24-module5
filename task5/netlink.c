/*
 *   ping            -> "pong"
 *   echo <text>     -> replies with <text>
 *   set <text>      -> stores <text> in the module and replies with it
 *   get             -> returns the stored message
 *   stats           -> number of requests and bytes received/sent
 *   reset           -> resets statistics
 */

#include <linux/module.h>
#include <linux/netlink.h>
#include <linux/skbuff.h>
#include <linux/mutex.h>
#include <linux/string.h>
#include <net/net_namespace.h>
#include <net/sock.h>

#define NETLINK_USER 31

#define MAX_MSG_LEN 256
#define REPLY_LEN 512

MODULE_LICENSE("GPL");
MODULE_AUTHOR("KairiSO");
MODULE_DESCRIPTION("Netlink kernel module exchanging data with userspace");

static struct sock *nl_sk;
static char stored_msg[MAX_MSG_LEN] = "Hello from kernel";

/* Statistics */
static unsigned long stat_requests;
static unsigned long stat_rx_bytes;
static unsigned long stat_tx_bytes;

static DEFINE_MUTEX(nl_lock);

/* Send a reply to the process that sent the request. */
static void send_reply(int pid, const char *reply, size_t len)
{
    struct sk_buff *skb_out;
    struct nlmsghdr *nlh;

    skb_out = nlmsg_new(len, GFP_KERNEL);
    if (!skb_out) {
        pr_err("netlink: failed to allocate reply skb\n");
        return;
    }

    nlh = nlmsg_put(skb_out, 0, 0, NLMSG_DONE, len, 0);
    if (!nlh) {
        pr_err("netlink: failed to put nlmsghdr\n");
        kfree_skb(skb_out);
        return;
    }
    NETLINK_CB(skb_out).dst_group = 0; /* unicast */
    memcpy(nlmsg_data(nlh), reply, len);

    if (nlmsg_unicast(nl_sk, skb_out, pid) < 0)
        pr_err("netlink: error sending reply to userspace\n");
    else
        stat_tx_bytes += len;
}

static void nl_recv_msg(struct sk_buff *skb)
{
    struct nlmsghdr *nlh;
    char cmd[MAX_MSG_LEN];
    char reply[REPLY_LEN];
    const char *payload;
    size_t payload_len;
    int pid;
    int reply_len;

    nlh = (struct nlmsghdr *)skb->data;
    if (!nlh || nlh->nlmsg_len < NLMSG_HDRLEN)
        return;

    payload = (const char *)nlmsg_data(nlh);
    payload_len = nlh->nlmsg_len - NLMSG_HDRLEN;
    if (payload_len >= sizeof(cmd))
        payload_len = sizeof(cmd) - 1;

    mutex_lock(&nl_lock);
    memcpy(cmd, payload, payload_len);
    cmd[payload_len] = '\0';

    /* Strip a trailing newline if present */
    while (payload_len > 0 && (cmd[payload_len - 1] == '\n' ||
                               cmd[payload_len - 1] == '\r'))
        cmd[--payload_len] = '\0';

    pid = nlh->nlmsg_pid;
    stat_requests++;
    stat_rx_bytes += payload_len;

    pr_info("netlink: received '%s' from pid %d\n", cmd, pid);

    if (strcmp(cmd, "ping") == 0) {
        reply_len = snprintf(reply, sizeof(reply), "pong");
    } else if (strcmp(cmd, "get") == 0) {
        reply_len = snprintf(reply, sizeof(reply), "%s", stored_msg);
    } else if (strcmp(cmd, "stats") == 0) {
        reply_len = snprintf(reply, sizeof(reply),
                             "requests=%lu rx_bytes=%lu tx_bytes=%lu",
                             stat_requests, stat_rx_bytes, stat_tx_bytes);
    } else if (strcmp(cmd, "reset") == 0) {
        stat_requests = 0;
        stat_rx_bytes = 0;
        stat_tx_bytes = 0;
        reply_len = snprintf(reply, sizeof(reply), "stats reset");
    } else if (strncmp(cmd, "set ", 4) == 0) {
        snprintf(stored_msg, sizeof(stored_msg), "%s", cmd + 4);
        reply_len = snprintf(reply, sizeof(reply), "stored: %s", stored_msg);
    } else if (strncmp(cmd, "echo ", 5) == 0) {
        reply_len = snprintf(reply, sizeof(reply), "%s", cmd + 5);
    } else {
        reply_len = snprintf(reply, sizeof(reply), "unknown command: %s",
                             cmd);
    }
    mutex_unlock(&nl_lock);

    if (reply_len < 0)
        return;
    if ((size_t)reply_len >= sizeof(reply))
        reply_len = sizeof(reply) - 1;

    send_reply(pid, reply, reply_len);
}

static struct netlink_kernel_cfg cfg = {
    .groups = 1,
    .input = nl_recv_msg,
};

static int __init nl_init(void)
{
    pr_info("netlink: entering %s\n", __func__);

    nl_sk = netlink_kernel_create(&init_net, NETLINK_USER, &cfg);
    if (!nl_sk) {
        pr_err("netlink: error creating socket\n");
        return -ENOMEM;
    }
    return 0;
}

static void __exit nl_exit(void)
{
    pr_info("netlink: exiting module\n");
    netlink_kernel_release(nl_sk);
}

module_init(nl_init);
module_exit(nl_exit);