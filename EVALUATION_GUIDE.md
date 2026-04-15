# Webserv Evaluation Guide

This file is meant as a quick oral-defense and testing guide for the 42
evaluation sheet.

## 1. Basic architecture

The server follows the classic HTTP server flow:

1. Parse the configuration file into `ServerConfig` and `Location` objects.
2. Create one listening socket per `(host, port)` pair.
3. Enter one main `poll()` loop.
4. Accept new clients when a listening socket becomes readable.
5. Read request bytes incrementally into a `Request`.
6. Match the request to a server/location and build a `Response`.
7. Send the response incrementally.
8. If a route is CGI, fork/exec the interpreter and keep the CGI pipes inside
   the same `poll()` loop.

## 2. Where to point the evaluator in code

### I/O multiplexing

- Main loop: `srcs/Server.cpp`, `Server::run`
- `poll()` fd registration: `srcs/Server.cpp`, `Server::updatePollFds`
- Client dispatch after `poll()`: `srcs/Server.cpp`, `Server::handleClient`
- Host-based server selection: `srcs/Server.cpp`, `Server::findServerForRequest`

How to explain it:

- We use `poll()`.
- There is only one main multiplexing loop.
- That same loop watches:
  - listening sockets for `POLLIN`
  - client sockets waiting for request bytes
  - client sockets waiting to flush a response
  - CGI stdin pipes for `POLLOUT`
  - CGI stdout pipes for `POLLIN`

### One read or write per client wakeup

- Client socket read path: `srcs/Client.cpp`, `Client::readData`
- Client socket write path: `srcs/Client.cpp`, `Client::writeData`
- Server dispatch that calls one of them: `srcs/Server.cpp`, `Server::handleClient`

How to explain it:

- A client socket is registered either for reading or for writing depending on
  its state.
- `readData()` performs one `recv()` call per wakeup.
- `writeData()` performs one `send()` call per wakeup for the socket buffer.
- Partial sends are tracked through `_bytesSent`.

### CGI

- Environment setup: `srcs/CGI.cpp`, `CGI::setupEnvironment`
- `fork()`/`execve()` path: `srcs/CGI.cpp`, `CGI::execute`
- Non-blocking CGI body writes: `srcs/CGI.cpp`, `CGI::writeBodyChunk`
- Non-blocking CGI output reads: `srcs/CGI.cpp`, `CGI::readOutputNonBlocking`

How to explain it:

- CGI stdin/stdout are pipes.
- The child process `dup2()`s them to `STDIN_FILENO` / `STDOUT_FILENO`.
- The parent keeps the pipe ends non-blocking and lets the same `poll()` loop
  drive them.

### Request routing and response building

- Request parsing: `srcs/Request.cpp`
- Route selection: `srcs/ServerConfig.cpp`, `ServerConfig::findLocation`
- Request processing: `srcs/Client.cpp`, `Client::processRequest`
- Static files / autoindex / upload / delete: `srcs/Client.cpp`
- Final response serialization: `srcs/Response.cpp`

## 3. Questions the evaluator may ask

### "Explain the basics of an HTTP server."

Suggested answer:

- A server listens on TCP sockets, accepts connections, reads an HTTP request,
  parses the method/URI/headers/body, decides which route handles it, builds an
  HTTP response with a status line + headers + body, and sends it back.
- For concurrency, this project uses one non-blocking event loop with `poll()`
  instead of one thread per client.

### "Which function did you use for I/O multiplexing?"

Suggested answer:

- We use `poll()`.

### "How does your equivalent of select work here?"

Suggested answer:

- Before each `poll()` call we rebuild the active fd list.
- Each fd is registered with the events we currently care about:
  `POLLIN` or `POLLOUT`.
- `poll()` blocks until one or more fds become ready.
- Then we dispatch exactly the matching action for each ready fd.

### "Do you use only one select/poll? How do you manage accept and client read/write?"

Suggested answer:

- Yes, one main `poll()` loop.
- Listening sockets are watched for `POLLIN`, which leads to `accept()`.
- Client sockets move through states: reading request, writing response, CGI
  running, closed.
- The registered events change with the state.

### "Where do you remove a client on socket errors?"

Show:

- `srcs/Server.cpp`, `Server::handleClient`
- `srcs/Server.cpp`, `Server::removeClient`
- `srcs/Client.cpp`, `Client::readData`
- `srcs/Client.cpp`, `Client::writeData`

Important oral point:

- We check both `0` and `< 0` cases on socket I/O return values.
- We do not branch on `errno` after `recv()` / `send()`.

## 4. Quick command checklist

### Build and run

```bash
make re
./webserv config/default.conf
./webserv config/test.conf
```

### Install siege

```bash
brew install siege
```

### Basic HTTP methods

```bash
curl -i http://127.0.0.1:8080/
curl -i -X POST -d "hello" http://127.0.0.1:8080/post_body
curl -i -X DELETE http://127.0.0.1:8080/uploads/some_file.txt
curl -i -X FOO http://127.0.0.1:8080/
```

### Body limit

```bash
curl -i -X POST -H "Content-Type: text/plain" --data "short" \
  http://127.0.0.1:8080/post_body

curl -i -X POST -H "Content-Type: text/plain" \
  --data "this body is intentionally longer than one hundred bytes ........................................" \
  http://127.0.0.1:8080/post_body
```

### Upload + get back

```bash
curl -i -F "file=@www/index.html" http://127.0.0.1:8080/uploads/
curl -i http://127.0.0.1:8080/uploads/
```

### Autoindex / static / redirect / wrong URL

```bash
curl -i http://127.0.0.1:8080/listing/
curl -i http://127.0.0.1:8080/redirect
curl -i http://127.0.0.1:8080/does-not-exist
```

### CGI

```bash
curl -i http://127.0.0.1:8080/cgi-bin/test.py
curl -i -X POST -d "" http://127.0.0.1:8080/directory/youpi.bla
```

### Hostname-based check

```bash
curl -i --resolve example.com:8080:127.0.0.1 http://example.com:8080/
curl -i --resolve other.com:8080:127.0.0.1 http://other.com:8080/
```

### Stress

```bash
siege -b -t30S http://127.0.0.1:8080/
siege -b -t30S http://127.0.0.1:8080/index.html
```

### Memory watch during siege

```bash
while true; do
  ps -o pid,rss,%mem,command -p "$(pgrep -n webserv)"
  sleep 1
done
```

## 5. Configuration points to demo

Use `config/default.conf` and `config/test.conf` as a base to demonstrate:

- multiple ports
- route-specific roots
- route-specific allowed methods
- default index file
- error pages
- upload directory
- CGI extension mapping
- redirects

## 6. Important caveats to know before the evaluation

These are worth knowing so you are not surprised during the defense:

### Host-based virtual hosts on the same port

Host matching is now resolved after the request headers are parsed:

- `Server::handleClient()` reads the `Host` header
- `Server::findServerForRequest()` maps it to the matching server block on that
  port
- `Config::findServer()` returns the matching `server_name`, or the default
  server for that port

You should still verify it live with `curl --resolve`, but the code path exists
for same-port virtual hosts.

### Duplicate bind handling

In `Server::setupListeningSockets()`, duplicate `(host, port)` pairs are
currently skipped instead of making the whole config fail. Be ready to explain
that design choice if asked.

### Regular file I/O vs socket/pipe I/O

All socket and CGI-pipe I/O is driven by the single `poll()` loop.
Regular file helpers are still synchronous for uploads, static files, and CGI
temporary files. Some evaluators only care about sockets/pipes here, but the
sheet wording is stricter, so be ready to discuss that nuance.

## 7. Suggested live code tour

If the evaluator says "show me where", this is a good order:

1. `srcs/Server.cpp::run`
2. `srcs/Server.cpp::updatePollFds`
3. `srcs/Server.cpp::handleClient`
4. `srcs/Server.cpp::findServerForRequest`
5. `srcs/Client.cpp::readData`
6. `srcs/Client.cpp::writeData`
7. `srcs/Client.cpp::processRequest`
8. `srcs/CGI.cpp::execute`
9. `srcs/CGI.cpp::writeBodyChunk`
9. `srcs/CGI.cpp::readOutputNonBlocking`
