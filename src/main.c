#include <sys/socket.h>
#include <arpa/inet.h>
#include <string.h>
#include <sysexits.h>
#include <netinet/ip_icmp.h>
#include <stdlib.h>
#include <err.h> 
#include <stdio.h>
#include <unistd.h>

uint16_t checksum(void *addr, size_t len) ;

int main() {
    
    struct sockaddr_in addr ; 
    const char *restrict src = "172.30.160.1";

    /* Allocating the Payload */

    uint8_t payload[] = "the payload"; 

    size_t msglen       = ICMP_MINLEN + sizeof(payload) ; 
    uint8_t *msg           =  malloc(msglen); 

    if (msg == NULL) {

        err(EX_OSERR, "malloc");

    }

    /* building the header */ 

    struct icmphdr *icmp    = (struct icmphdr * ) msg ;
    
    addr.sin_family         = AF_INET ; 
    addr.sin_port           = 0 ; 
    
    icmp->type              = ICMP_ECHO; 
    icmp->code              = 0 ; 
    icmp->checksum          = 0 ; 
    icmp->un.echo.id        =  htons(getpid());
    icmp->un.echo.sequence  = htons(1); 
    
    memcpy(msg + sizeof(struct icmphdr), payload, sizeof(payload));
    icmp->checksum      = checksum(msg , msglen) ; 
    
    /* Resolving the addres */

    int u_addr = inet_pton(addr.sin_family, src, &addr.sin_addr);
    if (u_addr != 1 ) {
        err(EX_OSERR, "addr");
    }

    /* Creating the Socket */

    int sockaf = socket(addr.sin_family, SOCK_RAW, IPPROTO_ICMP);
    if (sockaf == -1 ) {
        err(EX_OSERR, "socket");
    }

    int res = sendto(sockaf , msg , msglen , 0, (struct sockaddr *)&addr , sizeof(addr));

    if (res == -1 ) {
        err(EX_OSERR, "socket");
    }
    
    printf("%d\n", res);
    free(msg);
    return  0; 

}


uint16_t checksum(void *addr, size_t len) {
  uint16_t *word = addr;
  uint32_t result = 0;
  for (int i = 0; i < len / sizeof(uint16_t); i++) {
    result += *(word + i);
  }
  if (len % 2 == 1) {
    result += *((uint8_t *)addr + len - 1);
  }
  result = (result >> 16) + (result & 0xffff);
  // Carry the previous add.
  result = (result >> 16) + (result & 0xffff);
  return ~result;
}


