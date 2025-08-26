# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

## Build Commands

- `make` - Compile the hottpi web server
- `make clean` - Remove compiled binary
- `make install` - Install to /usr/local/bin/
- `./hottpi` - Run the server (listens on port 8080)

## Architecture

This is a single-file C web server implementation with the following key components:

### Configuration System
- All server configuration is centralized in the `Settings` structure (main.c:11-15)
- Default values are set in the global `server_settings` variable (main.c:22-26):
  - Port: 8080
  - Max connections: 100
  - Document root: "./public"
- No external configuration files - all settings are compile-time constants

### Threading Model
- Main thread accepts connections in a loop (main.c:158-183)
- Each client connection spawns a detached pthread via `handle_client()` (main.c:84-118)
- Client data is passed through dynamically allocated `ClientData` structure (main.c:17-20)
- Memory cleanup happens per-thread when connection closes

### HTTP Processing
- Only GET requests are supported (main.c:100-108)
- Basic MIME type detection based on file extensions (main.c:72-76)
- Static file serving from document root directory
- Simple HTTP/1.1 response headers with Connection: close

### Signal Handling
- SIGINT/SIGTERM trigger graceful shutdown (main.c:31-36)
- Global `server_running` flag controls main accept loop
- Server socket is properly closed on shutdown

The server serves files from the `public/` directory, with index.html as the default document for "/" requests.