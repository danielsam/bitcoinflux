// Copyright (c) 2025-2026 The Bitcoin Flux developers
// Distributed under the MIT software license, see the accompanying
// file COPYING or http://www.opensource.org/licenses/mit-license.php.

#ifndef BITCOIN_QT_FLUXCRYPTO_H
#define BITCOIN_QT_FLUXCRYPTO_H

#include <consensus/amount.h>
#include <key.h>
#include <primitives/transaction.h>
#include <script/script.h>
#include <uint256.h>
#include <univalue.h>
#include <util/transaction_identifier.h>

#include <string>
#include <vector>

namespace interfaces {
class Node;
}

struct FluxKeyMaterial {
    CKey key;
    std::string wif;
    std::string addr_wpkh;
    std::string addr_pkh;
};

struct FluxUtxo {
    Txid txid;
    uint32_t vout{0};
    CAmount amount{0};
    CScript script;
};

bool FluxGenerateKey(FluxKeyMaterial& out);
bool FluxParseKey(const std::string& secret, const std::string& password, FluxKeyMaterial& out, std::string& error);
bool FluxEncryptBIP38(const CKey& key, const std::string& password, std::string& out, std::string& error);

bool FluxScanUtxos(interfaces::Node& node, const FluxKeyMaterial& km, std::vector<FluxUtxo>& out, std::string& error);
bool FluxBuildSweep(const FluxKeyMaterial& km, const std::vector<FluxUtxo>& utxos, const std::string& dest,
                    CAmount fee_rate_sat_vb, std::string& hex, CAmount& send_amount, std::string& error);
bool FluxBuildEmbed(const FluxKeyMaterial& km, const std::vector<FluxUtxo>& utxos, const std::string& change_dest,
                    const std::vector<unsigned char>& data, CAmount fee_rate_sat_vb, std::string& hex, std::string& error);

std::string FluxClassifyRawTx(const UniValue& tx);
std::string FluxClassifyTx(const CTransaction& tx);

#endif // BITCOIN_QT_FLUXCRYPTO_H
