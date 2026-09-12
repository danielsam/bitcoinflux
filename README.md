# Bitcoin Flux

https://bitcoinflux.org

Bitcoin Flux is a branded [Bitcoin Knots](https://bitcoinknots.org) **29.3** node (`v29.3.knots20260507`, no RDTS). It is consensus-compatible with [Bitcoin Core](https://bitcoincore.org): same block and transaction validation rules, same P2P and RPC binary names (`bitcoind`, `bitcoin-cli`).

The operator UI (policy switches, mempool monitor, wallet tools) is a separate project and is not part of this daemon tree.

## What changed from Knots

Identity only:

- Client name: **Bitcoin Flux**
- Version suffix: `.flux20260911`
- Peer user-agent: `/Satoshi:29.3.0/Flux:20260911/`
- Homepage: https://bitcoinflux.org/
- Issues: https://github.com/danielsam/bitcoinflux/issues

Policy, mempool, and consensus behavior are unchanged from Knots 20260507. This build does **not** enable BIP110 / RDTS (`consensusrules=rdts`).

## Build (daemon + CLI)

```bash
cmake -B build -DBUILD_GUI=OFF
cmake --build build -j"$(nproc)"
./build/bin/bitcoind --version
```

See [doc/build-unix.md](doc/build-unix.md) and other [doc/build-*.md](doc) notes.

## License

Released under the MIT license. See [COPYING](COPYING). Copyright is held by the Bitcoin Core, Bitcoin Knots, and Bitcoin Flux developers.
