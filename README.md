# Webserver 🌐

A high-performance HTTP server developed in C++, focused on request processing, CGI support, and efficient connection management.

## 🏗️ Connection Lifecycle

The diagram below illustrates how a request is handled from the initial connection to the final response:

```text
      ┌─────────────┐
      │   ACCEPT    │
      │  (new fd)   │
      └──────┬──────┘
             │
             ▼
      ┌─────────────┐   recv()    ┌─────────────┐
      │   READING   │────────────▶│   PARSING   │
      │   REQUEST   │ (data in)   │   REQUEST   │
      └─────────────┘             └──────┬──────┘
             ▲                           │
             │                           ▼
             │                    ┌─────────────┐
             │    keep-alive      │  BUILDING   │
             │                    │  RESPONSE   │
             │                    └──────┬──────┘
             │                           │
             │                           ▼
             │                    ┌─────────────┐
             └────────────────────│   WRITING   │
                  (reset)         │  RESPONSE   │
                                  └──────┬──────┘
                                         │
                                         ▼
                               close (no keep-alive)
                                  ┌─────────────┐
                                  │    CLOSED   │
                                  └─────────────┘