#include "csapp.h"

void echo(int connfd);

/* 실행 */
int main (int argc, char **argv) // ex) char argv[0] ./server | argv[1] "8080"
//             ↑인자 개수    ↑인자 배열
{
    /* listen 소켓 만들기 */
    // open_listenfd: bind 가능한 addrinfo(소켓 파라미터)를 찾아 소켓에 바인딩한 뒤 listen 상태로 만든다 -> 그 소켓의 fd를 반환.
    int listenfd;
    listenfd = open_listenfd(argv[1]);

    /* connect 소켓 만들기*/
    while (1)
    {
        int connfd;
        // 크기가 충분한 소켓 저장소 구조체. sockaddr는 IPv4만 들어가는 C 표준 라이브러리 구조체(예전엔 14바이트면 충분)
        struct sockaddr_storage clientaddr;
        // socklen_t: 소켓 크기 타입의 unsigned int
        socklen_t clientlen = sizeof(clientaddr);
        // 포인터를 인자로 받는 이유: accept가 client의 주소-포드를 돌려줌, 또 실제 쓴 len도 반환함        
        connfd = accept(listenfd, (SA *)&clientaddr, &clientlen); //typedef struct sockaddr SA;
        
        // connet fd가 인자
        echo(connfd);
        close(connfd);
    }
}

/* 한 줄씩 읽고 써서 돌려보내기 */
void echo(int connfd)
{
    rio_t rp;     // rio_t: typedef struct으로 정의되어  struct 앞에 안써도 됨
    size_t n;
    char buf[MAXLINE]; // 8192 크기 배열
    Rio_readinitb(&rp, connfd); // rp 버퍼를 소켓에 연결
    
    // n: 읽은 한 줄의 byte | FIN 감지하면 return 0
    while ((n = Rio_readlineb(&rp, buf, MAXLINE)) != 0) // #define MAXLINE 8192
    {
        Rio_writen(connfd, buf, n); // n 바이트를 전부 보낼 때까지 반복하여 소켓에 write()
    }
}

