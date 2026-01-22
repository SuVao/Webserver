# Webserver 🌐

Um servidor HTTP desenvolvido em C++, focado no processamento de requisições, suporte a CGI e gerenciamento de conexões.

## 🏗️ Fluxo de Funcionamento

Abaixo está o ciclo de vida de uma requisição dentro do servidor:

```text
      ┌─────────────┐
      │   ACCEPT    │
      │  (novo fd)  │
      └──────┬──────┘
             │
             ▼
      ┌─────────────┐   recv()    ┌─────────────┐
      │   READING   │────────────▶│   PARSING   │
      │   REQUEST   │(dados chegam)│   REQUEST   │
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