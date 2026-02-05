# HTTP Server (C)

A minimal HTTP/1.1 server written in C. Listens on port **4221**, handles multiple clients with `select()`, and supports echo, user-agent, and file read/write routes.

## Requirements

- C23 compiler (GCC or Clang)
- [zlib](https://zlib.net/) (for gzip; e.g. `zlib1g-dev` on Debian/Ubuntu)
- CMake 3.13+ (optional)

## Build

**With the run script:**

```sh
./http-server.sh --directory /path/to/files
```

Builds with: `gcc -o build/http-server src/main.c -lz`.

**With CMake:**

```sh
mkdir -p build && cd build
cmake ..
make
```

## Usage

```sh
./build/http-server [--directory <path>]
```

- **`--directory <path>`** — Base directory for `/files/`. Omit to disable file serving.

Server listens on **0.0.0.0:4221**.

**Examples:**

```sh
./build/http-server --directory ./data
```

```sh
curl http://localhost:4221/
curl http://localhost:4221/echo/hello
curl http://localhost:4221/user-agent
curl -o out.bin http://localhost:4221/files/foo.txt
curl -X POST -d "content" http://localhost:4221/files/bar.txt
```

## API (routes)

| Method | Path | Description |
|--------|------|-------------|
| GET | `/` | 200 OK, empty body |
| GET | `/echo/<text>` | 200 OK, body = `<text>` (text/plain) |
| GET | `/user-agent` | 200 OK, body = request `User-Agent` (text/plain) |
| GET | `/files/<filename>` | 200 OK, file contents (application/octet-stream); needs `--directory` |
| POST | `/files/<filename>` | Writes body to file, 201 Created; needs `--directory` |
| * | * | 404 Not Found |

Path traversal (`..`) in `/files/` is rejected.

## Features

- Concurrent clients (select, configurable max)
- Client idle timeout (default 15s)
- Gzip response compression when client sends `Accept-Encoding: gzip`
- `Connection: close` supported

## Project layout

```
├── src/
│   ├── main.c              # Entry point
│   ├── args.c/h             # CLI argument parsing
│   ├── config.h             # Build and runtime constants
│   ├── types.h              # Shared structs (response_body_t, program_args_t, client_connection_t)
│   ├── http/
│   │   ├── request.c/h      # Request parsing (path, method, headers, body)
│   │   └── response.c/h     # Response construction and sending (with optional gzip)
│   ├── compression/
│   │   └── compression.c/h  # Gzip compression
│   ├── util/
│   │   └── fs.c/h           # Filesystem helpers (mkdir -p)
│   ├── handlers/
│   │   ├── handlers.h       # Router and handler declarations
│   │   ├── router.c         # Request routing and 200/404 dispatch
│   │   ├── echo.c           # GET /echo/<text>
│   │   ├── user_agent.c     # GET /user-agent
│   │   └── files.c          # GET/POST /files/<filename>
│   └── server/
│       ├── socket.c/h       # Server socket create/bind/listen
│       └── client_pool.c/h  # select() loop and client handling
├── CMakeLists.txt
├── http-server.sh
└── README.md
```
