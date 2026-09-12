// Copyright (c) 2025-2026 The Bitcoin Flux developers
// Distributed under the MIT software license, see the accompanying
// file COPYING or http://www.opensource.org/licenses/mit-license.php.

#include <qt/fluxrpc.h>

#include <interfaces/node.h>
#include <rpc/request.h>
#include <util/exception.h>

bool FluxRpc(interfaces::Node& node, const std::string& method, const UniValue& params, UniValue& result, std::string& error)
{
    try {
        result = node.executeRpc(method, params, /*uri=*/"");
        return true;
    } catch (const UniValue& obj) {
        error = obj.isObject() ? obj.write(2) : obj.getValStr();
        return false;
    } catch (const std::exception& e) {
        error = e.what();
        return false;
    }
}
