#ifndef API_SERVER_H
#define API_SERVER_H

#ifdef __cplusplus
extern "C" {
#endif

void api_server_start(int port);
void api_server_stop();

#ifdef __cplusplus
}
#endif

#endif // API_SERVER_H
