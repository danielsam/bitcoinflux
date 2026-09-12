// Copyright (c) 2025-2026 The Bitcoin Flux developers
// Distributed under the MIT software license, see the accompanying
// file COPYING or http://www.opensource.org/licenses/mit-license.php.

#ifndef BITCOIN_QT_FLUXRPC_H
#define BITCOIN_QT_FLUXRPC_H

#include <univalue.h>

#include <string>

namespace interfaces {
class Node;
}

/** In-process RPC helper. Never send private keys as arguments. */
bool FluxRpc(interfaces::Node& node, const std::string& method, const UniValue& params, UniValue& result, std::string& error);

#endif // BITCOIN_QT_FLUXRPC_H
