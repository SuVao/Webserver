┌─────────────┐
│   ACCEPT    │
│  (novo fd)  │
└──────┬──────┘
       │
       ▼
┌─────────────┐     recv()      ┌─────────────┐
│   READING   │────────────────▶│   PARSING   │
│   REQUEST   │  (dados chegam) │   REQUEST   │
└─────────────┘                 └──────┬──────┘
       ▲                               │
       │                               ▼
       │                        ┌─────────────┐
       │   keep-alive           │  BUILDING   │
       │                        │  RESPONSE   │
       │                        └──────┬──────┘
       │                               │
       │                               ▼
       │                        ┌─────────────┐
       └────────────────────────│   WRITING   │
              (reset)           │  RESPONSE   │
                                └──────┬──────┘
                                       │
                                       ▼ close (no keep-alive)
                                ┌─────────────┐
                                │   CLOSED    │
                                └─────────────┘
