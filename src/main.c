#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <string.h>
#include <sysexits.h>
#include <netinet/ip_icmp.h>
#include <netinet/ip.h>
#include <stdlib.h>
#include <err.h>
#include <stdio.h>
#include <unistd.h>
#include <poll.h>

#define CHECK_INTERVAL 5

typedef enum {
    STATE_NORMAL,
    STATE_DEGRADED,
    STATE_RECOVERY,
    STATE_ERROR
} state_t;

uint16_t checksum(void *addr, size_t len);
int Socket(int domain, int type, int protocol);
void ICMP_packet(uint8_t payload[], struct sockaddr_in *dest_addr,
                 const char *restrict src, uint8_t **msg, size_t *msglen);
ssize_t Sendto(int fd, const void *buf, size_t n, int flags,
               const struct sockaddr *addr, socklen_t addr_len);
int Recev(int fd, void *buf, size_t n, int flags,
          struct sockaddr *addr, socklen_t *addr_len);

const char *restrict src = "172.30.160.1";
uint8_t payload[] = "the payload";

int main(void)
{
    struct sockaddr_in dest_addr;
    struct sockaddr_in sender_addr;
    socklen_t sender_len = sizeof(sender_addr);

    uint8_t buf[1024];
    uint8_t *msg = NULL;
    size_t msglen = 0;

    ICMP_packet(payload, &dest_addr, src, &msg, &msglen);

    int sockfd = Socket(AF_INET, SOCK_RAW, IPPROTO_ICMP);

    if (Sendto(sockfd, msg, msglen, 0,
               (struct sockaddr *)&dest_addr, sizeof(dest_addr)) == -1) {
        free(msg);
        return EX_OSERR;
    }

    int ret = Recev(sockfd, buf, sizeof(buf), 0,
                    (struct sockaddr *)&sender_addr, &sender_len);

    free(msg);

    //sleep(CHECK_INTERVAL);
    return ret;
}

uint16_t checksum(void *addr, size_t len)
{
    uint16_t *word = addr;
    uint32_t result = 0;
    size_t i;

    for (i = 0; i < len / sizeof(uint16_t); i++) {
        result += word[i];
    }
    if (len % 2 == 1) {
        result += *((uint8_t *)addr + len - 1);
    }
    result = (result >> 16) + (result & 0xffff);
    result = (result >> 16) + (result & 0xffff);
    return (uint16_t)~result;
}

int Socket(int domain, int type, int protocol)
{
    int sockfd = socket(domain, type, protocol);
    if (sockfd == -1) {
        err(EX_OSERR, "socket");
    }
    return sockfd;
}

void ICMP_packet(uint8_t payload[], struct sockaddr_in *dest_addr,
                 const char *restrict src, uint8_t **msg, size_t *msglen)
{
    *msglen = ICMP_MINLEN + sizeof(payload);
    *msg = malloc(*msglen);
    if (*msg == NULL) {
        err(EX_OSERR, "malloc");
    }

    struct icmphdr *icmp = (struct icmphdr *)*msg;

    dest_addr->sin_family = AF_INET;
    dest_addr->sin_port = 0;

    icmp->type = ICMP_ECHO;
    icmp->code = 0;
    icmp->checksum = 0;
    icmp->un.echo.id = htons((uint16_t)getpid());
    icmp->un.echo.sequence = htons(1);

    memcpy(*msg + sizeof(struct icmphdr), payload, sizeof(payload));
    icmp->checksum = checksum(*msg, *msglen);

    if (inet_pton(AF_INET, src, &dest_addr->sin_addr) != 1) {
        err(EX_OSERR, "addr");
    }
}

ssize_t Sendto(int fd, const void *buf, size_t n, int flags,
               const struct sockaddr *addr, socklen_t addr_len)
{
    ssize_t res = sendto(fd, buf, n, flags, addr, addr_len);
    if (res == -1) {
        err(EX_OSERR, "sendto");
    }
    return res;
}

int Recev(int fd, void *buf, size_t n, int flags,
          struct sockaddr *addr, socklen_t *addr_len)
{
    struct pollfd fds = {
        .fd = fd,
        .events = POLLIN
    };

    int resp = poll(&fds, 1, 2000);

    if (resp == -1) {
        err(EX_OSERR, "poll");
    }
    if (resp == 0) {
        printf("Timeout\n");
        return -1;
    }

    ssize_t res = recvfrom(fd, buf, n, flags, addr, addr_len);
    if (res == -1) {
        err(EX_OSERR, "recvfrom");
    }

    struct iphdr *ip_header = (struct iphdr *)buf;
    if (ip_header->protocol != IPPROTO_ICMP) {
        printf("Not ICMP\n");
        return -1;
    }

    struct icmphdr *icmp_reply =
        (struct icmphdr *)((uint8_t *)buf + (ip_header->ihl * 4));

    if (icmp_reply->type != ICMP_ECHOREPLY) {
        printf("Not Echo Reply\n");
        return -1;
    }

    if (ntohs(icmp_reply->un.echo.id) != (uint16_t)getpid()) {
        printf("Reply is not for our ping\n");
        return -1;
    }

    if (ntohs(icmp_reply->un.echo.sequence) != 1) {
        printf("Wrong sequence\n");
        return -1;
    }

    printf("Valid reply received\n");
    return 0;
}