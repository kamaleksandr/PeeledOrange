/* 
 * File:   tcp_server.cpp
 * Author: kamyshev.a
 * 
 * Created on 30 July 2019, 16:02
 */
#include <arpa/inet.h>
#include <netinet/tcp.h>
#include <string.h>
#include <math.h>
#include <sys/eventfd.h>

#include "highload/tcp_server.h"
#include "common/common.h"

#ifdef TLS_MODE
#include "ssl/open_ssl.h"

#include <sys/stat.h>
#define CHECK_SSL_PERIOD 3600
#endif


#define LISTEN_QUEUE_SIZE 256
#define RECV_BUFFER_SIZE 1024

#define CHECK_EXPIRED_STEP 100

using namespace highload;
using namespace types;
using namespace common;

#ifdef TLS_MODE
common::Timer ssl_timer;
uint64_t ssl_time = 0;

void CheckSSLCertificat(std::string path) {

#ifdef DEBUG_MODE  
  Log(2, " [TCPServer] Check SSL certificate\r\n");
#endif  

  FILE *file = fopen((path + "fullchain.pem").c_str(), "r");
  if (!file) {
    Log(0, " [TCPServer] Check SSL certificat fail: '%s'\r\n", strerror(errno));
    return;
  }
  struct stat statbuf;
  fstat(fileno(file), &statbuf);
  fclose(file);
  if (!ssl_time)
    ssl_time = statbuf.st_mtim.tv_sec;
  if (ssl_time < statbuf.st_mtim.tv_sec)
    Restart(" [TCPServer] Updated certificate found, restart\r\n");
}
#endif

static inline connection_data_t* NewConnection() {
  try {
    return new connection_data_t;
  } catch (std::exception &e) {
    Restart(" [TCPServer] Create new connection_data_t failed (%s)\r\n", e.what());
  }
  return 0;
}

static inline uint8_t* NewUInt8(uint32_t size) {
  try {
    return new uint8_t[size];
  } catch (std::exception &e) {
    Restart(" [TCPServer] NewChar( %d ) failed (%s)\r\n", size, e.what());
  }
  return 0;
}

TCPServer::TCPServer() {
  now_time = getSystemTime();
  current_time = now_time;
  OnSecTimer = [] {
  };
}

bool TCPServer::Open() {

#ifdef DATABASE_CLIENT 
  if (!db_client) {
    Log(0, " [TCPServer] No database client specified\r\n");
    return 0;
  }
#endif

#ifdef FILE_ASYNC   
  if (!fs_client) {
    Log(0, " [TCPServer] No filesystem client specified\r\n");
    return 0;
  }
#endif

#ifdef TLS_MODE
  try {
    ssl.reset(new openssl::TOpenSSL);
  } catch (std::exception &e) {
    Log(0, " [TCPServer] %s", e.what());
    return 0;
  }
  ssl_dir_path = ini_file.ReadString("tcp server", "ssl_dir_path", "");
  if (ssl_dir_path.empty())
    ssl_dir_path = ParentDirectory(name);
  else if (ssl_dir_path[ssl_dir_path.size() - 1] != '/')
    ssl_dir_path += "/";
  Log(1, (" [TCPServer] SSL certificate directory: '"
    + ssl_dir_path + "'\r\n").c_str());
  (*ssl).certificat = ssl_dir_path + "fullchain.pem";
  (*ssl).private_key = ssl_dir_path + "privkey.pem";
  if (!(*ssl).GetContext()) {
    Log(0, " [TCPServer] GetSSL failed\r\n");
    while (const char *err = openssl::GetErrorString())
      Log(0, " [OpenSSL] %s\r\n", err);
    return 0;
  }
  CheckSSLCertificat(ssl_dir_path);
#endif

  Log(1, " [TCPServer] Opened \r\n");
  return 1;
}

TCPServer::~TCPServer() {
#ifdef FILE_ASYNC
  if (fs_client) {
    fs_client->Close();
  }
#endif
  Multiplexer::Close();
}

int32_t TCPServer::ReceiveData(connection_data_t *cd) {

#ifdef TLS_MODE
  int res = BIO_read(cd->bio,
    cd->input.data.get() + cd->input.size,
    cd->input.capacity - cd->input.size);
  if (res == -1) { // it is possible to check error EPIPE (Broken pipe)
    Log(2, " [TCPServer] BIO write failed\r\n");
    while (const char *err = openssl::GetErrorString())
      Log(2, " [OpenSSL] %s\r\n", err);
  }
  return res;
#else
  return recv(cd->sock_fd,
    cd->input.data.get() + cd->input.size,
    cd->input.capacity - cd->input.size, MSG_NOSIGNAL);
#endif
  return 0;
}

int32_t TCPServer::SendData(context_data_t &cx, const void* data, uint32_t size) {
#ifdef TLS_MODE
  int res = BIO_write(cd->bio, data, size);
  if (res == -1) { // it is possible to check error EPIPE (Broken pipe)
    Log(2, " [TCPServer] BIO write failed\r\n");
    while (const char *err = openssl::GetErrorString())
      Log(2, " [OpenSSL] %s\r\n", err);
  }
  return res;
#else
  connection_data_t* cd = cx.connection;


    if (!cd) {
        fprintf(stderr, " [TCPServer] SendData: cd is null\n");
        return -1;
    }
    if (!data || size == 0) {
        fprintf(stderr, " [TCPServer] SendData: data is null or size=0\n");
        return -1;
    }


  // Если выходной буфер пуст — отправляем сразу
  if (cd->output.size == 0) {
    int32_t sent = send(cd->sock_fd, data, size, MSG_NOSIGNAL);
    if (sent > 0) {
      if (sent < size) {
        // частичная отправка — остаток в буфер
        if (!cd->output.ensure(size - sent)) {
          Log(1, " [TCPServer] Output buffer overflow\r\n");
          return -1;
        }
        memcpy(cd->output.data.get(), (const uint8_t*) data + sent, size - sent);
        cd->output.size = size - sent;
        cd->output.pos = 0;
        cx.connection->ready = 0;
        modifyFD(cd->sock_fd, EPOLLIN | EPOLLOUT);
      }
      return sent;
    } else if (sent == -1 && (errno == EAGAIN || errno == EWOULDBLOCK)) {
      // Буфер занят — копируем всё в output и ждём EPOLLOUT
      if (!cd->output.ensure(size - sent)) {
        Log(0, " [TCPServer] Output buffer overflow\r\n");
        return -1;
      }
      memcpy(cd->output.data.get() + cd->output.size, data, size);
      cd->output.size += size;
      cd->output.pos = 0;
      cx.connection->ready = 0;
      modifyFD(cd->sock_fd, EPOLLIN | EPOLLOUT);
    } else {
      return -1;
    }
  }

  if (!cd->output.ensure(size)) {
    return -1;
  }

  memcpy(cd->output.data.get() + cd->output.size, data, size);
  cd->output.size += size;
  if (cx.connection->ready)
    FlushOutput(cx);
  return size;
#endif
}

void TCPServer::FlushOutput(types::context_data_t& cx) {
  connection_data_t* cd = cx.connection;
  if (!cd || cd->output.size == 0) return;

  int32_t sended = send(cd->sock_fd,
    cd->output.data.get() + cd->output.pos,
    cd->output.size - cd->output.pos,
    MSG_NOSIGNAL);

  if (sended > 0) {
    cd->output.pos += sended;
    if (cd->output.pos >= cd->output.size) {
      cd->output.size = 0;
      cd->output.pos = 0;
      cx.connection->ready = 1; // всё отправлено   
      modifyFD(cd->sock_fd, EPOLLIN);
    } else {
      cx.connection->ready = 0; // осталось  
      modifyFD(cd->sock_fd, EPOLLIN | EPOLLOUT);
    }
  } else if (sended == -1 && (errno == EAGAIN || errno == EWOULDBLOCK)) {
    cx.connection->ready = 0;
    modifyFD(cd->sock_fd, EPOLLIN | EPOLLOUT);
  } else {
    cd->close_connection = 1;
  }
}

void TCPServer::EraseExpiredConnections() {
  int checked = 0;
  bool done = false;

  auto port_it = server_ports.begin();
  if (last_checked_port) {
    port_it = server_ports.find(last_checked_port);
    if (port_it == server_ports.end()) {
      port_it = server_ports.begin();
      last_checked_port = 0;
    }
  }

  for (; port_it != server_ports.end() && !done; ++port_it) {
    auto& conns = port_it->second->connections;
    auto it = conns.begin();

    if (last_checked_fd) {
      it = conns.find(last_checked_fd);
      if (it == conns.end()) {
        it = conns.begin();
        last_checked_fd = 0;
      }
    }

    for (; it != conns.end();) {
      if (it->second->last_time + it->second->timeout < now_time) {
        it = conns.erase(it);
      } else {
        ++it;
      }

      if (++checked >= CHECK_EXPIRED_STEP) {
        done = true;
        if (it != conns.end()) {
          last_checked_fd = it->first;
        } else {
          last_checked_fd = 0;
        }
        break;
      }
    }

    if (done) {
      last_checked_port = port_it->first;
      break;
    } else {
      last_checked_fd = 0;
      last_checked_port = 0;
    }
  }
}

void TCPServer::ConnectionProcessing(context_data_t & cx) {

#ifdef TLS_MODE
  if (!cx.connection->handshake) {
    if (BIO_do_handshake(cd->bio) == 1)
      cx.connection->handshake = 1;
    return;
  }
#endif

#ifdef DEBUG_MODE
  if (cx.connection->input.size > cx.connection->input.capacity) {
    Log(2, " [TCPServer] Invalid input buffer, capacity = %d, size = %d\r\n",
      cx.connection->input.capacity, cx.connection->input.size);
    Disconnect(cx);
    return;
  }
#endif 

  int32_t res = ReceiveData(cx.connection);

  //Log(2, " [TCPServer] Receive data, size = %d\r\n", res);  

  if (res < 1) {

#ifdef DEBUG_MODE
    if (res == -1) {
      Log(2, " [TCPServer] Receive data failed (%s)\r\n", strerror(errno));
    }
#endif

    Disconnect(cx);
    return;
  }
  cx.connection->last_time = now_time;
  cx.connection->input.size += res;

  //Log(3, " [TCPServer] Receive data, input size = %d, pos = %d, required_size = %d\r\n"
  //  , cd->input.size, cd->input.pos, cd->required_size);  

  if (cx.connection->required_size) {
    if (cx.connection->required_size > cx.connection->input.size) return;
    cx.connection->required_size = 0;
  }

  OnReadData(cx);

  if (cx.connection->close_connection) {

#ifdef DEBUG_MODE
    Log(3, " [TCPServer] Close connection after processing(%d)\r\n",
      cx.connection->sock_fd);
#endif

    Disconnect(cx);
    return;
  }

#ifdef DEBUG_MODE
  if (cx.connection->input.pos > cx.connection->input.size) {
    Log(2, " [TCPServer] Invalid input buffer, size = %d, pos = %d\r\n",
      cx.connection->input.size, cx.connection->input.pos);
    Disconnect(cx);
    return;
  }
#endif

  cx.connection->input.size -= cx.connection->input.pos;
  if (!cx.connection->required_size &&
    cx.connection->input.size > cx.server->max_header_size) {

#ifdef DEBUG_MODE
    Log(2, " [TCPServer] Excess max header size %d\r\n",
      cx.server->max_header_size);
#endif

    Disconnect(cx);
    return;
  }
  if (cx.connection->required_size)
    required_capacity = ceil((float) cx.connection->required_size /
    (float) RECV_BUFFER_SIZE) * RECV_BUFFER_SIZE + RECV_BUFFER_SIZE;
  else required_capacity = ceil((float) cx.connection->input.size /
    (float) RECV_BUFFER_SIZE) * RECV_BUFFER_SIZE + RECV_BUFFER_SIZE;
  if (cx.connection->input.capacity != required_capacity) { // change receive buffer capacity
    buf = NewUInt8(required_capacity);
    if (cx.connection->input.size)
      memcpy(buf, cx.connection->input.data.get() + cx.connection->input.pos, cx.connection->input.size);
    cx.connection->input.data.reset(buf);
    cx.connection->input.capacity = required_capacity;
  } else if (cx.connection->input.size)
    memcpy(cx.connection->input.data.get(), cx.connection->input.data.get() + cx.connection->input.pos, cx.connection->input.size);
  cx.connection->input.pos = 0;
}

#ifdef TLS_MODE

void SSLError(std::string message) {
  while (const char *err = openssl::GetErrorString())
    Log(0, " [OpenSSL] %s\r\n", err);
  Restart(message.c_str());
}
#endif

void TCPServer::OnTimer(uint32_t unixtime) {

  now_time = unixtime;

#ifdef DATABASE_CLIENT
  for (auto &c : db_clients) {
    c->OnTimer(now_time);
  }
#endif     

  if (now_time - current_time) {
    current_time = now_time;
    EraseExpiredConnections();
    OnSecTimer();

#ifdef TLS_MODE   
    if (ssl_timer.getSec() > CHECK_SSL_PERIOD) {
      ssl_timer.Start();
      CheckSSLCertificat(ssl_dir_path);
    }
#endif      
  } else if (last_checked_fd) EraseExpiredConnections();
}

void TCPServer::OnEvent(int32_t fd) {
  context_data_t cx;
  auto port = server_ports.find(fd);
  if (port != server_ports.end()) {
    cx.server = port->second.get();
    sockaddr_in client_addr;
    socklen_t sin_size = sizeof (sockaddr_in);
    //fcntl(listener->sock_fd, F_SETFL, fcntl(listener->sock_fd, F_GETFL, 0) | O_NONBLOCK);
    int32_t sock_fd = accept4(fd, (sockaddr*) & client_addr, &sin_size, SOCK_NONBLOCK);
    //int32_t sock_fd = accept(fd, (sockaddr*) & client_addr, &sin_size);
    if (sock_fd == -1) {
      Log(1, " [TCPServer] Accept failed (%s)\r\n", strerror(errno));
      return;
    }

    int enableNoDelay = 1;
    // Для Windows: (char*)&enableNoDelay, для Linux: (void*)&enableNoDelay
    int result = setsockopt(sock_fd, IPPROTO_TCP, TCP_NODELAY,
      (char*) &enableNoDelay, sizeof (enableNoDelay));
    if (result < 0) {
      Log(1, " [TCPServer] Failed to set TCP_NODELAY: (%s)\r\n", strerror(errno));
    }


#if defined(AUX_MODE) && defined(SPEC_LOG)
    SpecLog(" [TCPServer] Client connected(%d) to '%s'\r\n",
      sock_fd, cx.server->name.c_str());
#endif

#ifdef DEBUG_MODE
    Log(3, " [TCPServer] Client connected(%d) to '%s'\r\n",
      sock_fd, cx.server->name.c_str());
#endif

    p_connection_t pcd(NewConnection());
    cx.connection = pcd.get();
    cx.connection->sock_fd = sock_fd;
    cx.connection->input.data.reset(NewUInt8(RECV_BUFFER_SIZE));
    cx.connection->input.capacity = RECV_BUFFER_SIZE;
    cx.connection->last_time = now_time;
    cx.connection->timeout = cx.server->connect_timeout;

#ifdef TLS_MODE
    BIO *bio = BIO_new_socket(sock_fd, BIO_NOCLOSE);
    if (!bio) SSLError(" [TCPServer] BIO_new_socket failed\r\n");
    if (!(cx.connection->bio = BIO_new_ssl((*ssl).GetContext(), 0)))
      SSLError(" [TCPServer] BIO_new_ssl failed\r\n");
    SSL *ssl = 0;
    BIO_get_ssl(cd->bio, &ssl);
    if (!ssl) return;
    SSL_set_mode(ssl, SSL_MODE_AUTO_RETRY);
    SSL_set_bio(ssl, bio, bio);
#endif

    OnConnect(cx);
    if (!addFD(sock_fd, EPOLLIN /*| EPOLLOUT*/)) return;
    cx.server->connections[sock_fd] = std::move(pcd);
    return;
  }

#ifdef DATABASE_CLIENT
  for (auto &c : db_clients) {
    if (c->DataProcessing(fd)) return;
  }
  //if (db_client->DataProcessing(fd)) return;
#endif

#ifdef FILE_ASYNC
  if (fs_client->DataProcessing(fd)) return;
#endif

  if (!getContext(fd, cx)) {
    //RemoveFD(fd);
    return;
  }
  ConnectionProcessing(cx);
}

void TCPServer::OnWrite(int32_t fd) {
  context_data_t cx;
  if (!getContext(fd, cx)) return;
  cx.connection->ready = 1;
  FlushOutput(cx);
}

void TCPServer::OnDisconnect(int32_t fd) {
  context_data_t cx;
  if (!getContext(fd, cx)) return;
  Disconnect(cx);
}

void TCPServer::Disconnect(types::context_data_t & cx) {

#if defined(AUX_MODE) && defined(SPEC_LOG)
  SpecLog(" [TCPServer] Client disconnect(%d) from '%s'\r\n",
    cx.connection->sock_fd, cx.server->name.c_str());
#endif  

#ifdef DEBUG_MODE
  Log(2, " [TCPServer] Client disconnect(%d) from '%s'\r\n",
    cx.connection->sock_fd, cx.server->name.c_str());
#endif

  OnDisconnect(cx);
  cx.server->connections.erase(cx.connection->sock_fd); 
}

bool TCPServer::AddListenSocket(p_server_port_t psp) {
  server_port_t *sp = psp.get();
  sp->sock_fd = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
  if (sp->sock_fd == -1) {
    Log(0, " [TCPServer] Create listening socked failed (%s)\r\n", strerror(errno));
    return 0;
  }

  sockaddr_in srv_addr;
  srv_addr.sin_family = AF_INET;
  srv_addr.sin_port = htons(sp->port);
  srv_addr.sin_addr.s_addr = INADDR_ANY;
  sockaddr_in *psrv_addr = &srv_addr;

  int32_t val = 1;
  //setsockopt(sp->sock_fd, SOL_SOCKET, SO_OOBINLINE, (void *)&val, sizeof(int));
  setsockopt(sp->sock_fd, SOL_SOCKET, SO_REUSEADDR, &val, sizeof ( val));
  setsockopt(sp->sock_fd, SOL_SOCKET, SOCK_NONBLOCK, &val, sizeof ( val));

  if (bind(sp->sock_fd, (sockaddr*) psrv_addr, sizeof (sockaddr)) == -1) {
    Log(0, " [TCPServer] Bind socket address failed (%s)\r\n", strerror(errno));
    return 0;
  }

  if (listen(sp->sock_fd, LISTEN_QUEUE_SIZE) == -1) {
    Log(0, " [TCPServer] Create listen queue failed (%s)\r\n", strerror(errno));
    return 0;
  }
  if (!addFD(sp->sock_fd, EPOLLIN)) {
    Log(0, " [TCPServer] Listening socket '%s', port = %d was not added\r\n",
      sp->name.c_str(), sp->port);
    return 0;
  }

  Log(1, " [TCPServer] Added listen socket '%s', port = %d, fd = %d\r\n",
    sp->name.c_str(), sp->port, sp->sock_fd);

  server_ports[sp->sock_fd] = move(psp);
  return 1;
}

void TCPServer::Start() {

#ifdef DATABASE_CLIENT 
  if (!db_client) {
    Log(0, " [TCPServer] No database client specified\r\n");
    return;
  }
#endif

#ifdef FILE_ASYNC

#endif

  Multiplexer::Start();
  Log(1, " [TCPServer] Started \r\n");
}

void TCPServer::Close() {
  Multiplexer::Close();
  Log(1, " [TCPServer] Stopped \r\n");
}

bool TCPServer::getContext(int32_t fd, context_data_t & cx) {
  auto it_srv = server_ports.begin();
  for (; it_srv != server_ports.end(); it_srv++) {
    auto it_cnt = it_srv->second->connections.find(fd);
    if (it_cnt == it_srv->second->connections.end()) continue;
    cx.connection = it_cnt->second.get();
    cx.server = it_srv->second.get();
    return 1;
  }
  return 0;
}

int32_t TCPServer::getPortByName(std::string name) {
  auto it_srv = server_ports.begin();
  for (; it_srv != server_ports.end(); it_srv++) {
    if (it_srv->second->name == name)
      return it_srv->second->port;
  }
  return -1;
}




