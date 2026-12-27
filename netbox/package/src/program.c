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
#include <signal.h>
#include <time.h>
#include <stdint.h>

#define CHECK_INTERVAL      5
#define TARGET              "10.0.2.2" 
#define FAIL_THRESHOLD      3           /* consecutive failures before DEGRADED */
#define MAX_RECOVERY        3             /* max recovery attempts */
#define RECOVERY_COOLDOWN   10       /* seconds to wait after recovery */
#define LOG_FILE            "/tmp/supervisor.log"

typedef enum {
    STATE_NORMAL,
    STATE_DEGRADED,
    STATE_RECOVERY,
    STATE_ERROR
} state_t;

static volatile sig_atomic_t running = 1 ;

int check_target(void);
void log_msg(state_t state);

uint16_t checksum(void *addr, size_t len);

int Socket(int domain, int type, int protocol);

void ICMP_packet(uint8_t payload[], struct sockaddr_in *dest_addr,
    const char *restrict src, size_t payload_len, uint8_t **msg,
    size_t *msglen);

ssize_t Sendto(int fd, const void *buf, size_t n, int flags,
    const struct sockaddr *addr, socklen_t addr_len);

int Recev(int fd, void *buf, size_t n, int flags,
    struct sockaddr *addr, socklen_t *addr_len);

char *timestamp(void);
            
void handle_signal(int sig){
    (void)sig ; 
    running = 0 ; 
}

int main(void){

    signal(SIGINT, handle_signal);
    signal(SIGTERM, handle_signal);
    
    state_t state = STATE_NORMAL ;
    int ok = 0 ; 
    int failure_count = 0 ; 
    int recovery_count = 0 ; 

    const char *msg = "ping connection start !!! ";

    log_msg(msg);

    while(running) {
        switch (state) {
            case STATE_NORMAL : 
                ok = check_target();
                if (!ok) {
                    failure_count++;
                    if( failure_count >= FAIL_THRESHOLD ) {
                        state = STATE_DEGRADED ;
                        msg =  "The target isn't responding after 3 attemps";
                    } else {
                        msg = "Missing connection"; 
                    }
                }else {
                    failure_count = 0 ;
                    msg = "Connection is stable "; 
                }
            log_msg(msg);

            break ;
            
            case STATE_DEGRADED : 
                ok = check_target();
                if(ok){
                    state = STATE_NORMAL;
                    failure_count = 0 ; 
                    recovery_count = 0 ; 
                    msg = "the Connection with target is back !! " ;
                }else{
                    state = STATE_RECOVERY ; 
                    recovery_count ++ ;
                    msg = "in recovevry process ";
                }
                log_msg(state);
                break ; 

            case STATE_RECOVERY : 
                sleep(RECOVERY_COOLDOWN);
                ok = check_target();
                if(ok){
                    state = STATE_NORMAL ; 
                    failure_count = 0 ; 
                    recovery_count = 0 ;
                    msg = "the Connection with target is back !! " ;
                } else {
                    recovery_count++;
                    if(recovery_count >= MAX_RECOVERY ) {
                        state = STATE_ERROR ; 
                        msg = "recoverring process is failed after 3 attemps ";
                    }else {
                        state = STATE_RECOVERY ; 
                        msg = "in recovevry process ";
                    }
                }
                log_msg(msg);
                break ;
            case STATE_ERROR : 
                msg  = "Quitting the process !! ";
                log_msg(msg);
                running = 0 ;
                break ; 
        }
        if(state != STATE_ERROR )
        {
            sleep(CHECK_INTERVAL);
        }
    }
    return 0 ; 
}

void log_msg(char msg[]){
    const char *time = timestamp();

    FILE *f = fopen(LOG_FILE, "a");
    if(f){
        fprintf(f,"[%s] MACHINE STATE => %s \n", time, msg);
        fclose(f);
    }
}

char *timestamp(void) {
    static char buf[80];
    time_t now = time(NULL);
    struct tm *t = localtime(&now);
    strftime(buf, sizeof(buf), "%Y-%m-%d %H:%M:%S", t);
    return buf;
}

int check_target(void)
{   
    uint8_t payload[] = "the payload";
    struct sockaddr_in dest_addr;
    struct sockaddr_in sender_addr;
    socklen_t sender_len = sizeof(sender_addr);

    uint8_t buf[1024];
    uint8_t *msg = NULL;
    size_t msglen = 0;

    ICMP_packet(payload, &dest_addr, TARGET, sizeof(payload), &msg, &msglen);

    int sockfd = Socket(AF_INET, SOCK_RAW, IPPROTO_ICMP);

    if (Sendto(sockfd, msg, msglen, 0,
               (struct sockaddr *)&dest_addr, sizeof(dest_addr)) == -1) {
        free(msg);
        close(sockfd);
        return 0;
    }

    int ret = Recev(sockfd, buf, sizeof(buf), 0,
                    (struct sockaddr *)&sender_addr, &sender_len);

    free(msg);
    close(sockfd);
    return ret == 0 ;
}

uint16_t checksum(void *addr, size_t len)
{
    uint8_t *bytes = addr;
    uint32_t result = 0;
    size_t i = 0;

    for (; i + 1 < len; i += 2) {
        result += ((uint32_t)bytes[i] << 8) | bytes[i + 1];
    }
    if (i < len) {
        result += (uint32_t)bytes[i] << 8;
    }
    result = (result >> 16) + (result & 0xffff);
    result = (result >> 16) + (result & 0xffff);
    return htons((uint16_t)~result);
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
                 const char *restrict src, size_t payload_len,
                 uint8_t **msg, size_t *msglen)
{
    *msglen = ICMP_MINLEN + payload_len;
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

    memcpy(*msg + sizeof(struct icmphdr), payload, payload_len);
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

    return 0;
}