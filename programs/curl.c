/* curl.c - deliberately small plain-HTTP/1.0 client for miniOS.
 * Supports "curl [-o file] http://host[:port]/path".  It is not a full curl
 * implementation: no TLS, IPv6, redirects, proxy or chunked decoding. */
#include <sys/types.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <netdb.h>
#include <arpa/inet.h>
#include <unistd.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>

static void usage(void)
{
    fprintf(stderr, "usage: curl [-o file] http://host[:port]/path\n");
}

static int send_all(int fd, const char *buf, size_t len)
{
    size_t done = 0;
    while (done < len) {
        ssize_t n = send(fd, buf + done, len - done, 0);
        if (n <= 0) return -1;
        done += (size_t)n;
    }
    return 0;
}

int main(int argc, char **argv)
{
    const char *url = NULL;
    const char *output = NULL;
    char host[256], path[1024], request[1400];
    char *slash, *colon;
    int arg = 1, fd = -1, outfd = 1;
    unsigned port = 80;
    struct addrinfo hints, *result = NULL, *ai;
    char *response = NULL;
    size_t used = 0, capacity = 65536;
    int status = 1;

    while (arg < argc) {
        if (strcmp(argv[arg], "-o") == 0 && arg + 1 < argc) {
            output = argv[arg + 1];
            arg += 2;
        } else if (argv[arg][0] == '-') {
            usage();
            return 2;
        } else {
            url = argv[arg++];
            break;
        }
    }
    if (!url || arg != argc || strncmp(url, "http://", 7) != 0) {
        usage();
        return 2;
    }
    url += 7;
    slash = strchr(url, '/');
    if (!slash) slash = (char *)"";
    if ((size_t)(slash - url) >= sizeof(host) || strlen(slash) >= sizeof(path)) {
        usage();
        return 2;
    }
    memcpy(host, url, (size_t)(slash - url));
    host[slash - url] = 0;
    strcpy(path, slash);
    colon = strrchr(host, ':');
    if (colon) {
        port = (unsigned)strtoul(colon + 1, NULL, 10);
        if (!port || port > 65535) { usage(); return 2; }
        *colon = 0;
    }
    if (!host[0]) { usage(); return 2; }
    if (output) {
        outfd = open(output, O_WRONLY | O_CREAT | O_TRUNC, 0644);
        if (outfd < 0) { perror("open"); return 1; }
    }

    memset(&hints, 0, sizeof(hints));
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_STREAM;
    if (getaddrinfo(host, NULL, &hints, &result) != 0 || !result) {
        fprintf(stderr, "curl: cannot resolve %s\n", host);
        goto done;
    }
    for (ai = result; ai; ai = ai->ai_next)
        ((struct sockaddr_in *)ai->ai_addr)->sin_port = htons((uint16_t)port);
    for (ai = result; ai; ai = ai->ai_next) {
        fd = socket(AF_INET, SOCK_STREAM, 0);
        if (fd < 0) continue;
        if (connect(fd, ai->ai_addr, ai->ai_addrlen) == 0) break;
        close(fd);
        fd = -1;
    }
    if (fd < 0) { fprintf(stderr, "curl: connection failed\n"); goto done; }

    {
        int n = snprintf(request, sizeof(request),
                         "GET %s HTTP/1.0\r\nHost: %s\r\nConnection: close\r\n\r\n",
                         path[0] ? path : "/", host);
        if (n < 0 || (size_t)n >= sizeof(request) || send_all(fd, request, (size_t)n) < 0) {
            fprintf(stderr, "curl: send failed\n");
            goto done;
        }
    }

    response = malloc(capacity);
    if (!response) { fprintf(stderr, "curl: out of memory\n"); goto done; }
    for (;;) {
        ssize_t n;
        if (used == capacity) {
            char *next;
            capacity *= 2;
            next = realloc(response, capacity);
            if (!next) { fprintf(stderr, "curl: out of memory\n"); goto done; }
            response = next;
        }
        n = recv(fd, response + used, capacity - used, 0);
        if (n < 0) { fprintf(stderr, "curl: read failed\n"); goto done; }
        if (n == 0) break;
        used += (size_t)n;
    }
    if (used == 0) { fprintf(stderr, "curl: empty response\n"); goto done; }

    /* HTTP/1.0 closes at EOF.  Skip the header block and write only the body. */
    {
        size_t i, body = used;
        for (i = 0; i + 3 < used; i++) {
            if (response[i] == '\r' && response[i + 1] == '\n' &&
                response[i + 2] == '\r' && response[i + 3] == '\n') {
                body = i + 4;
                break;
            }
        }
        if (body == used) { fprintf(stderr, "curl: malformed HTTP response\n"); goto done; }
        if (write(outfd, response + body, used - body) != (ssize_t)(used - body)) {
            fprintf(stderr, "curl: output failed\n");
            goto done;
        }
    }
    status = 0;

done:
    if (response) free(response);
    if (result) freeaddrinfo(result);
    if (fd >= 0) close(fd);
    if (outfd != 1) close(outfd);
    return status;
}
