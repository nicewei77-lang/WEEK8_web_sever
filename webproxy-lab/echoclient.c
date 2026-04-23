#include "csapp.h"

int main(int argc, char **argv)    
{   
    /* 클라이언트 소켓을 만들고 connect: 임시 포트-주소 구조채  bind -> 서버에 SYN 패킷(연결요청 신호) 전송 소켓 fd 반환*/
    int clientfd = open_clientfd(argv[1], argv[2]);
    rio_t rp; // rio 버퍼
    Rio_readinitb(&rp, clientfd); 
    char buf[MAXLINE];

    while(Fgets(buf, MAXLINE, stdin) != NULL) // 키보드에서 읽기 | arg: 텍스트배열/최대사이즈/키보드입력
    {   
        Rio_writen(clientfd, buf, strlen(buf)); // 서버에 보내기
        Rio_readlineb(&rp, buf, MAXLINE); // 서버 응답 읽기
        Fputs(buf, stdout); // 화면 출력
    }
    close(clientfd);
}