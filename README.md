# Webserv

A non-blocking HTTP server written in **C++98**.

## Overview

The project implements a server that reads configuration files, accepts TCP connections, parses HTTP requests, selects a route, and sends HTTP responses.

The architecture is based on a single `poll()` event loop rather than one thread per client. The event loop handles listening sockets, client socket activity, and the pipes used by CGI processes.

## Implemented areas

The source tree is organised around the following responsibilities:

- **Server and client lifecycle:** listening sockets, accepting connections, client state, and I/O dispatch.
- **Configuration:** server blocks, locations, and request-to-location selection.
- **HTTP requests and responses:** request parsing, response construction, headers, and body handling.
- **Static content:** serving files and directory listing behaviour.
- **Request methods:** handling of the methods and routes configured by the project.
- **CGI:** launching an interpreter with `fork()`/`execve()` and communicating through pipes.
- **Utilities and MIME types:** shared helpers and content-type mapping.

The repository also includes configuration examples, a test website, and an evaluation guide.

## Build

Requirements: a C++ compiler with C++98 support and GNU Make.

```bash
make
```

The executable is named `webserv`.

## Run

```bash
./webserv config/default.conf
```

A second configuration is available at `config/test.conf`.

## Test with curl

```bash
curl -i http://127.0.0.1:8080/
curl -i -X POST -d "hello" http://127.0.0.1:8080/post_body
curl -i http://127.0.0.1:8080/listing/
```

The actual host, port, routes, and supported behaviour depend on the configuration file.

## Make targets

```bash
make clean
make fclean
make re
```

## Project structure

- `srcs/`: server, client, configuration, HTTP, CGI, and utility implementations.
- `includes/`: C++ declarations.
- `config/`: example server configurations.
- `www/`: sample web content.
- `YoupiBanane/`: test resources.
- `EVALUATION_GUIDE.md`: additional architecture and test notes.

## Concepts

TCP sockets, non-blocking I/O, `poll()`, HTTP request parsing, routing, CGI, process management, pipes, and C++98 design.

## Repository hygiene

Generated binaries and object files are currently present in the repository. They should be removed from version control after confirming that the source and Makefile reproduce them. Review the included subject PDF and third-party test assets before making the repository public.
