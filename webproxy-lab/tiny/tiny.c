/* $begin tinymain */
/*
 * tiny.c - A simple, iterative HTTP/1.0 Web server that uses the
 *     GET method to serve static and dynamic content.
 *
 * Updated 11/2019 droh
 *   - Fixed sprintf() aliasing issue in serve_static(), and clienterror().
 */
#include "csapp.h"

void doit(int fd);
void read_requesthdrs(rio_t *rp);
int parse_uri(char *uri, char *filename, char *cgiargs);
void serve_static(int fd, char *filename, int filesize);
void get_filetype(char *filename, char *filetype);
void serve_dynamic(int fd, char *filename, char *cgiargs);
void clienterror(int fd, char *cause, char *errnum, char *shortmsg,
                 char *longmsg);

int main(int argc, char **argv)
{
  int listenfd, connfd;
  char hostname[MAXLINE], port[MAXLINE];
  socklen_t clientlen;
  struct sockaddr_storage clientaddr;

  /* Check command line args */
  if (argc != 2)
  {
    fprintf(stderr, "usage: %s <port>\n", argv[0]);
    exit(1);
  }

  listenfd = Open_listenfd(argv[1]);
  while (1)
  {
    clientlen = sizeof(clientaddr);
    connfd = Accept(listenfd, (SA *)&clientaddr,
                    &clientlen); // line:netp:tiny:accept
    Getnameinfo((SA *)&clientaddr, clientlen, hostname, MAXLINE, port, MAXLINE,
                0);
    printf("Accepted connection from (%s, %s)\n", hostname, port);
    doit(connfd);  // line:netp:tiny:doit
    Close(connfd); // line:netp:tiny:close
  }
}
/* 서버가 에러를 감지했을 때 client에게 에러 응답 */
void clienterror(int fd, char *cause, char *errnum, char *shortmsg, char *longmsg)
{
  /*
  ** 바디 형식 **
  <html>
  <title>Tiny Error</title>
  <body>
    errnum: shortmsg
    longmsg: cause
  </body>
</html>
  */

  char buf[MAXLINE], body[MAXBUF]; // 버퍼 만들기: buf- 응답라인+헤더, body - 전체 html 바디
  
  /* 바디 만들기 */
  sprintf(body, "<html><title>Tiny Error</title>"); // body는 Content-length 측정 때문에 전체를 다 만든 다음에 전송
  sprintf(body, "%s<body>%s: %s", body, errnum, shortmsg); // body를 앞에 두고 이어붙인다. 그렇지 않으면 덮어쓴다.
  sprintf(body, "%s%s: %s</body></html>", body, longmsg, cause); // 에러 메세지에 들어갈 변수들은 추후 doit()이 제공(하드코딩된 에러 메세지 조건문)
  
  /*
  ** 응답라인 + 헤더 + 빈 줄 형식 **
  HTTP/1.0 404 Not found\r\n        ← 응답 라인
  Content-type: text/html\r\n       ← 헤더
  Content-length: 143\r\n           ← 헤더
  \r\n                              ← 빈 줄 (헤더 끝)
  */

  /* 응답라인 만들기 */
  sprintf(buf, "HTTP/1.0 %s %s\r\n", errnum, shortmsg);
  Rio_writen(fd, buf, strlen(buf));
  /* 헤더 만들기 */
  sprintf(buf, "Content-type: text/html\r\n");
  Rio_writen(fd, buf, strlen(buf)); // 헤더는 한 줄씩 저장하고 전송. Rio_writen: 소켓 fd에 n 바이트 write().
  sprintf(buf, "Content-length: %zu\r\n", strlen(body));
  Rio_writen(fd, buf, strlen(buf));
  /* 빈 줄 */
  sprintf(buf, "\r\n");
  Rio_writen(fd, buf, strlen(buf));
  Rio_writen(fd, body, strlen(body)); // 바디는 HTTP 순서상 마지막에 전송: 응답라인 - 헤더 - 빈 줄 - 바디
}

/* 
client 요청 헤더 읽고 버리기(빈 줄 전까지) 
Tiny는 요청 헤더를 쓰지 않음(요청 라인만 씀) 그래도 읽고 버려야 기존 데이터가 사라짐. 스트림은 중간을 건너뛰거나 비울 수 없고 순서대로 읽어야 다음 데이터로 넘어갈 수 있다.
*/

void read_requesthdrs(rio_t *rp)
{
  char buf[MAXLINE];
  Rio_readlineb(rp, buf, MAXLINE);
  while(strcmp(buf, "\r\n")) // strcmp: 표준 함수, 두 문자열 같으면 0 반환(아니면 다른 값)
  {
    Rio_readlineb(rp, buf, MAXLINE); // 마지막 인자는 최대 읽을 바이트 수
  }
}

/* uri를 읽고 filename, cgiargs, 컨텐츠 유형 반환(1=static, 0=dynamic) */
int parse_uri(char *uri, char *filename, char *cgiargs)
{
  /* static: uri에 "cgi-bin" 없으면 정적 컨텐츠 */
  if (strstr(uri, "cgi-bin") == NULL)
  {
    // 경우 1: URI = "/index.html" → filename = "./index.html" (이 디렉토리에는 없음)
    strcpy(filename, ".");
    strcat(filename, uri); // strcat은 이어쓰기(strcpy는 덮어쓰기)

    // 경우 2: URI = "/" → filename = "./home.html" (기본 파일)
    if (uri[strlen(uri) - 1] == '/')
    {
      strcat(filename, "home.html");
    }
    cgiargs = ""; // 정적 컨텐츠는 CGI 인자 없음
    return 1;
  }

  /* dynamic: uri에 "cgi-bin" 있으면 동적 컨텐츠 */
  else
  {
    // 경우 3: URI = "/cgi-bin/adder?15000&213"
    // → filename = "./cgi-bin/adder", cgiargs = "15000&213"
    char *ptr = index(uri, '?'); // '?' 위치 찾기. index()는 포인터 반환, 없으면 NULL
    if (ptr) // '?' 찾은 경우
    {
      strcpy(cgiargs, ptr+1); // '?' 이후를 cgiargs에 먼저 복사 (순서 중요)
      *ptr = '\0'; // '?'를 '\0'으로 바꿔 uri를 "/cgi-bin/adder"로 자르기
    }
    else // '?' 없는 경우: cgiargs 없음
    {
      *cgiargs = '\0'; // strcpy(cgiargs, "");랑 같음
    }
    strcpy(filename, ".");
    strcat(filename, uri); // filename = "./cgi-bin/adder"
    return 0;
  }
}

/* filename의 확장자 확인하여 MIME type 저장(paese_uri로부터의 filename) */
void get_filetype(char *filename, char *filetype) // filetype 버퍼에 저장
{
  if(strstr(filename, ".html"))
  {
    strcpy(filetype, "text/html");
  }
  else if (strstr(filename, ".jpg"))
  {
    strcpy(filetype, "image/jpeg");
  }
  else if (strstr(filename, ".gif"))
  {
    strcpy(filetype, "image/gif");
  }
  else if (strstr(filename, ".png"))
  {
    strcpy(filetype, "image/png");
  }
  else
  {
    strcpy(filetype, "text/plain");
  }
}

/* static 전송: 디스크 파일을 읽어서 클라이언트 소켓으로 전송 */
void serve_static(int fd, char *filename, int filesize)
{
  int srcfd;                  // 파일 디스크립터 (Open() 결과)
  char *srcp;                 // 파일 내용이 연결된 메모리 주소 (Mmap() 결과)
  char filetype[MAXLINE];     // MIME 타입 저장 버퍼 (ex. "text/html")
  char buf[MAXLINE];          // 응답 라인/헤더 임시 저장 버퍼

  /* MIME 타입 결정: filename 확장자 보고 filetype에 저장 */
  get_filetype(filename, filetype);

  /* 파일 열기: Mmap()이 fd를 요구하기 때문에 먼저 Open()으로 fd 획득 */
  srcfd = Open(filename, O_RDONLY, 0);

  /* 응답 라인 + 헤더 전송: 한 줄씩 buf에 저장 후 소켓으로 전송 */
  sprintf(buf, "HTTP/1.0 200 OK\r\n");
  Rio_writen(fd, buf, strlen(buf));
  sprintf(buf, "Server: Tiny Web Server\r\n");
  Rio_writen(fd, buf, strlen(buf));
  sprintf(buf, "Connection: close\r\n");
  Rio_writen(fd, buf, strlen(buf));
  sprintf(buf, "Content-length: %d\r\n", filesize);
  Rio_writen(fd, buf, strlen(buf));
  sprintf(buf, "Content-type: %s\r\n\r\n", filetype); // \r\n\r\n: 마지막 헤더 + 빈 줄
  Rio_writen(fd, buf, strlen(buf));

  /* 바디 전송: 파일을 가상 메모리에 직접 연결 후 소켓으로 전송 */
  srcp = Mmap(0, filesize, PROT_READ, MAP_PRIVATE, srcfd, 0); // 파일 내용을 메모리에 연결
  Close(srcfd);                    // Mmap() 후 fd 불필요, 닫기
  Rio_writen(fd, srcp, filesize);  // 메모리에서 소켓으로 바디 전송
  Munmap(srcp, filesize);          // 메모리 연결 해제 (안 하면 메모리 누수)
}

void serve_dynamic(int fd, char *filename, char *cgiargs)
{
  char buf[MAXLINE];
  char *emptylist[] = {NULL};
  /* 응답 라인, Server 헤더 전송 */
  sprintf(buf, "HTTP/1.0 200 OK\r\n");
  Rio_writen(fd, buf, strlen(buf));
  sprintf(buf, "Server: Tiny Web Server\r\n");
  Rio_writen(fd, buf, strlen(buf));
  /* 자식 프로세스 복사 후 프로그램 실행 */
  if (fork() == 0) // 현재 프로세스 복사: fd 메모리, 메모리 | 자식 프로세스 실행
  {
    setenv("QUERY_STRING", cgiargs, 1); // 환경변수 세팅
    Dup2(fd, STDOUT_FILENO); // stdout이 가리키는 곳을 client socket으로 바꾼다
    Execve(filename, emptylist, environ); // 자식 프로세스를 adder 프로그램으로 교체
  }
  else
  {
    Wait(NULL); // adder가 끝날 때까지 블로킹. 자식 종료 후 부모가 수거 => 좀비 방지
  }
}

/* 핸들러: HTTP 요청 하나를 처음부터 끝까지 처리 */
void doit(int fd)
{
  char buf[MAXLINE];
  char method[MAXLINE], uri[MAXLINE], version[MAXLINE]; // 요청 라인 파싱 결과
  rio_t rio;                                             // RIO 버퍼 (소켓 읽기용)
  char filename[MAXLINE], cgiargs[MAXLINE];              // parse_uri() 결과: 파일 경로, CGI 인자
  int is_static;                                         // 1=정적, 0=동적
  struct stat sbuf;                                      // 파일 정보 (크기, 권한 등)

  /* 요청 라인 읽기: "GET /index.html HTTP/1.0" 형태 */
  Rio_readinitb(&rio, fd);                               // rio와 소켓 fd 연결
  Rio_readlineb(&rio, buf, MAXLINE);                     // 요청 라인 한 줄 읽기
  sscanf(buf, "%s %s %s", method, uri, version);         // 공백 기준으로 세 부분 분리

  /* GET 아닌 메서드는 501 에러. return으로 함수 종료 → else 불필요 */
  if (strcasecmp(method, "GET")) {
    clienterror(fd, method, "501", "Not implemented", "Tiny does not implement this method");
    return;
  }

  /* 요청 헤더 읽고 버리기: tiny는 헤더 내용을 쓰지 않음.
   * 안 읽으면 소켓 버퍼에 헤더가 남아 다음 읽기가 꼬임 */
  read_requesthdrs(&rio);

  /* URI 파싱: filename, cgiargs 추출 + static/dynamic 판단
   * ex) /index.html → filename="./index.html", is_static=1
   * ex) /cgi-bin/adder?15000&213 → filename="./cgi-bin/adder", cgiargs="15000&213", is_static=0 */
  is_static = parse_uri(uri, filename, cgiargs);

  /* 파일 존재 확인: stat() 실패 = 파일 없음 → 404 */
  if (stat(filename, &sbuf) < 0) {
    clienterror(fd, filename, "404", "Not found", "Tiny couldn't find this file");
    return;
  }

  if (is_static) {
    /* 정적 컨텐츠: 일반 파일이고 읽기 권한 있어야 함 */
    if (!(S_ISREG(sbuf.st_mode)) || !(S_IRUSR & sbuf.st_mode)) {
      clienterror(fd, filename, "403", "Forbidden", "Tiny couldn't read the file");
      return;
    }
    /* sbuf.st_size: stat()이 채워준 파일 크기 (Content-length에 쓰임) */
    serve_static(fd, filename, sbuf.st_size);
  }
  else {
    /* 동적 컨텐츠: 일반 파일이고 실행 권한 있어야 함 */
    if (!(S_ISREG(sbuf.st_mode)) || !(S_IXUSR & sbuf.st_mode)) {
      clienterror(fd, filename, "403", "Forbidden", "Tiny couldn't run the CGI program");
      return;
    }
    serve_dynamic(fd, filename, cgiargs);
  }
}