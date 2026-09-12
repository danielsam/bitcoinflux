# Bitcoin Flux

https://bitcoinflux.org

Bitcoin Flux is a branded [Bitcoin Knots](https://bitcoinknots.org) **29.3** node (`v29.3.knots20260507`, no RDTS). It is consensus-compatible with [Bitcoin Core](https://bitcoincore.org): same block and transaction validation rules, same P2P and RPC binary names (`bitcoind`, `bitcoin-cli`, `bitcoin-qt`).

`bitcoin-qt` **is** the node (in-process). Give it its own datadir. Do not open a datadir that a running `bitcoind` already has locked.

## What changed from Knots

Identity and the desktop operator screens. Policy, mempool, and consensus behavior stay Knots 20260507. This build does **not** enable BIP110 / RDTS (`consensusrules=rdts`).

- Client name: **Bitcoin Flux**
- Version suffix: `.flux20260911`
- Peer user-agent: `/Satoshi:29.3.0/Flux:20260911/`
- Homepage: https://bitcoinflux.org/
- Issues: https://github.com/danielsam/bitcoinflux/issues

## Build daemon only (default)

`BUILD_GUI` defaults to **OFF**, so a daemon-only tree does not need Qt.

```bash
git clone https://github.com/danielsam/bitcoinflux.git
sudo apt-get install build-essential cmake pkgconf python3 \
  libevent-dev libboost-dev libsqlite3-dev libzmq3-dev
cmake -B build -DBUILD_GUI=OFF -DWITH_ZMQ=ON
cmake --build build -j"$(nproc)"
./build/bin/bitcoind --version
```

## Build the Bitcoin Flux desktop client

Same tree as Core/Knots: `bitcoin-qt` is produced when `BUILD_GUI=ON`.

```bash
git clone https://github.com/danielsam/bitcoinflux.git
sudo apt-get install build-essential cmake pkgconf python3 \
  libevent-dev libboost-dev libsqlite3-dev libzmq3-dev \
  qtbase5-dev qttools5-dev qttools5-dev-tools libqrencode-dev
cmake -B build -DBUILD_GUI=ON -DWITH_ZMQ=ON
cmake --build build -j"$(nproc)"
cmake --install build   # on the test machine only
bitcoin-qt
```

Run the binary from `build/bin/bitcoin-qt` if you skip install. See [doc/build-unix.md](doc/build-unix.md) and the other [doc/build-*.md](doc) notes.

## License

Released under the MIT license. See [COPYING](COPYING). Copyright is held by the Bitcoin Flux, Bitcoin Knots, and Bitcoin Core developers.
