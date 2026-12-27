/*
 * user.c: userspace part for the netlink kernel module.
 * Usage: ./netlink_user [command]
 *   ./netlink_user                -> sends "ping"
 *   ./netlink_user echo hello     -> sends "echo hello"
 *   ./netlink_user set "message"  -> stores message in the module
 *   ./netlink_user get            -> returns the stored message
 *   ./netlink_user stats          -> returns statistics
 *   ./netlink_user reset          -> resets statistics
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/socket.h>
#include <linux/netlink.h>

#define NETLINK_USER 31
#define MAX_PAYLOAD 1024

int main(int argc, char **argv)
{
    int sock_fd;
    struct sockaddr_nl src_addr, dest_addr;
    struct nlmsghdr *nlh = NULL;
    struct iovec iov;
    struct msghdr msg;
    char payload[MAX_PAYLOAD];
    ssize_t ret;

    /* Build the command string from the arguments */
    if (argc < 2) {
        snprintf(payload, sizeof(payload), "ping");
    } else {
        payload[0] = '\0';
        for (int i = 1; i < argc; i++) {
            if (i > 1)
                strncat(payload, " ", sizeof(payload) - strlen(payload) - 1);
            strncat(payload, argv[i], sizeof(payload) - strlen(payload) - 1);
        }
    }

    sock_fd = socket(AF_NETLINK, SOCK_RAW, NETLINK_USER);
    if (sock_fd < 0) {
        perror("socket");
        return 1;
    }

    memset(&src_addr, 0, sizeof(src_addr));
    src_addr.nl_family = AF_NETLINK;
    src_addr.nl_pid = getpid();
    if (bind(sock_fd, (struct sockaddr *)&src_addr, sizeof(src_addr)) < 0) {
        perror("bind");
        close(sock_fd);
        return 1;
    }

    memset(&dest_addr, 0, sizeof(dest_addr));
    dest_addr.nl_family = AF_NETLINK;
    dest_addr.nl_pid = 0;     /* kernel */
    dest_addr.nl_groups = 0;  /* unicast */

    nlh = (struct nlmsghdr *)malloc(NLMSG_SPACE(MAX_PAYLOAD));
    if (!nlh) {
        perror("malloc");
        close(sock_fd);
        return 1;
    }
    memset(nlh, 0, NLMSG_SPACE(MAX_PAYLOAD));
    nlh->nlmsg_len = NLMSG_LENGTH(strlen(payload));
    nlh->nlmsg_pid = getpid();
    nlh->nlmsg_flags = 0;
    memcpy(NLMSG_DATA(nlh), payload, strlen(payload));

    iov.iov_base = (void *)nlh;
    iov.iov_len = nlh->nlmsg_len;
    memset(&msg, 0, sizeof(msg));
    msg.msg_name = (void *)&dest_addr;
    msg.msg_namelen = sizeof(dest_addr);
    msg.msg_iov = &iov;
    msg.msg_iovlen = 1;

    printf("Sending to kernel: %s\n", payload);
    if (sendmsg(sock_fd, &msg, 0) < 0) {
        perror("sendmsg");
        free(nlh);
        close(sock_fd);
        return 1;
    }

    /* For receiving use the whole buffer, not just the request length,
     * otherwise a longer kernel reply would be truncated.
     */
    memset(nlh, 0, NLMSG_SPACE(MAX_PAYLOAD));
    iov.iov_len = NLMSG_SPACE(MAX_PAYLOAD);

    ret = recvmsg(sock_fd, &msg, 0);
    if (ret < 0) {
        perror("recvmsg");
        free(nlh);
        close(sock_fd);
        return 1;
    }

    nlh = (struct nlmsghdr *)iov.iov_base;
    if (ret > NLMSG_HDRLEN)
        printf("Received from kernel: %.*s\n",
               (int)(ret - NLMSG_HDRLEN), (char *)NLMSG_DATA(nlh));
    else
        printf("Received empty reply from kernel\n");

    free(nlh);
    close(sock_fd);
    return 0;
}
