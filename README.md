# Mini Redis

A small key-value server written in C from scratch, with no external libraries. It speaks RESP, the Redis protocol, so standard clients such as `valkey-cli` and `redis-cli` work with it.

I built it to learn how networked servers work: sockets, protocol parsing, event loops and persistence.

## Features

- TCP server that handles up to 64 clients at once in a single thread, using `poll()`
- Incremental RESP parser that supports split messages and pipelining
- Hash table with separate chaining
- Key expiration
- Persistence through an append-only file (AOF)
- Automated tests, run against a build with AddressSanitizer

| Command | Description | Reply |
|---|---|---|
| `PING` | Check the connection | `PONG` |
| `SET key value [EX seconds]` | Store a value, with an optional expiration | `OK` |
| `GET key` | Read a value | The value, or `(nil)` |
| `DEL key` | Delete a key | `1` if deleted, `0` if missing |
| `EXPIRE key seconds` | Set an expiration | `1` if set, `0` if the key is missing |
| `PEXPIREAT key ms` | Set the exact expiration time (Unix time in ms) | `1` if set, `0` if the key is missing |
| `TTL key` | Seconds left | Seconds, `-1` without expiration, `-2` if missing |

## Getting started

You need Linux, `gcc`, `make`, and `valkey-cli` or `redis-cli` as the client.

```bash
git clone https://github.com/Lake56/mini-redis
cd mini-redis
make
./server
```

The server listens on `127.0.0.1:6379`, so stop any other Redis or Valkey server using that port. From another terminal:

```console
$ valkey-cli set name Ana EX 60
OK
$ valkey-cli get name
"Ana"
$ valkey-cli ttl name
(integer) 60
$ valkey-cli del name
(integer) 1
```

Data is kept in `appendonly.aof`, in the directory you started it from.

## Tests

With `./server` running, run this in another terminal:

```bash
make test
```

The tests cover every command except a direct `PEXPIREAT`, plus invalid commands, malformed messages, a command split in two and two commands in one message. They write to the running server, using the keys `a`, `b` and `c`.

`make` builds with `-fsanitize=address`, so memory errors are reported while the tests run, and leaks when the server stops with `Ctrl+C`.

## How it works

When a client sends `SET name Ana`, the server:

1. **Receives the bytes.** [`event_loop.c`](event_loop.c) waits with `poll()` until a client sends something, then adds it to that client's buffer.
2. **Parses the command.** [`resp.c`](resp.c) checks that the message is complete and finds its three arguments: `SET`, `name` and `Ana`.
3. **Runs it.** [`command.c`](command.c) recognizes `SET` and calls the hash table.
4. **Stores the data.** [`hash_table.c`](hash_table.c) hashes `name` to choose a slot and saves a copy of the key and the value.
5. **Saves it to disk.** [`aof.c`](aof.c) appends the command to `appendonly.aof`.
6. **Replies.** `command.c` sends `OK` to the client.

`GET` follows the same path but skips step 5, because it changes nothing.

Two tasks run in the background of the same loop: [`expire.c`](expire.c) removes expired keys every 100 ms, and `aof.c` forces the file to disk about once per second.

At startup, [`server.c`](server.c) replays `appendonly.aof` to rebuild the data before accepting clients.

## Design decisions

**One thread with `poll()`.** Commands run one at a time, so the hash table needs no locks. The cost is that a slow operation delays every client.

**A buffer per client.** TCP is a stream: one `recv()` may bring half a command or several. Each client keeps its unprocessed bytes until a command is complete.

**The parser does not copy.** Arguments point into the client's buffer and carry their length. Only the hash table copies them, when a value must outlive the message.

**Two ways to expire keys.** An expired key is removed when it is accessed, so it is never returned. A sweep every 100 ms also removes the ones nobody asks for.

**Absolute expiration times on disk.** `EXPIRE` is saved as `PEXPIREAT` with the exact time. Saving "10 seconds" would give the key 10 new seconds on every restart.

**`fsync` about once per second.** Each write is handed to the operating system before the reply, so it survives a `kill -9`. A power failure can lose around the last second of writes. Calling `fsync` on every write would be safer but slower.

**Recovery from a cut file.** If the last command in the file is incomplete, it is discarded and the rest is loaded.

**`TCP_NODELAY`.** The server sends many small replies. Nagle's algorithm held them back and made pipelined requests much slower, so it is disabled.

## Benchmarks

Requests per second, higher is better:

| Test | Mini Redis | Valkey | Mini Redis / Valkey |
|---|---:|---:|---:|
| `SET` | 124,378 | 203,666 | 61% |
| `GET` | 178,253 | 198,020 | 90% |
| `SET`, pipeline of 16 | 154,560 | 884,956 | 17% |
| `GET`, pipeline of 16 | 454,545 | 1,515,152 | 30% |

Measured on an Intel Core i3-10100F at 3.60 GHz, with client and server on the same machine. Each figure is a single run of 100,000 requests with the default settings of `valkey-benchmark` (50 clients, 3-byte values, a single key). Mini Redis was compiled with `-O2` and no sanitizer, and both servers had the AOF enabled.

`GET` comes close to Valkey without pipelining. With pipelining the gap grows: Mini Redis makes one `send()` per reply and one file write per `SET`, instead of grouping them.

To reproduce them, run each server in its own terminal:

```bash
make server_release && ./server_release
valkey-server --port 6380 --save "" --appendonly yes --dir /tmp
```

Then measure port `6379` (Mini Redis) and port `6380` (Valkey):

```bash
valkey-benchmark -p 6379 -t set,get -n 100000 -q
valkey-benchmark -p 6379 -t set,get -n 100000 -P 16 -q
```

The warning about `CONFIG` is expected, since Mini Redis does not implement that command.

## Limitations

- Strings are the only data type, and keys and values are limited to 1024 bytes each.
- The hash table has a fixed 1024 slots and does not grow, so it slows down with many keys.
- The AOF is never compacted, so it grows with every write. Errors while writing to it are not reported.
- Replies are not buffered, so a client that stops reading can block the server.
- There is no authentication or encryption. The server only accepts local connections.