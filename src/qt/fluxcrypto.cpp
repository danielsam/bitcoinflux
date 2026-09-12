// Copyright (c) 2025-2026 The Bitcoin Flux developers
// Distributed under the MIT software license, see the accompanying
// file COPYING or http://www.opensource.org/licenses/mit-license.php.

#include <qt/fluxcrypto.h>
#include <qt/fluxrpc.h>

#include <addresstype.h>
#include <base58.h>
#include <core_io.h>
#include <crypto/aes.h>
#include <crypto/hmac_sha256.h>
#include <crypto/sha256.h>
#include <hash.h>
#include <interfaces/node.h>
#include <key_io.h>
#include <script/interpreter.h>
#include <script/sign.h>
#include <script/signingprovider.h>
#include <span.h>
#include <support/cleanse.h>
#include <util/strencodings.h>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <stdexcept>
#include <vector>

namespace {

// Compact scrypt (RFC 7914) for BIP38 — N=16384, r=8, p=8, dkLen=64.
static inline uint32_t Ror32(uint32_t a, unsigned b) { return (a >> b) | (a << (32 - b)); }
static void Salsa20_8(uint32_t B[16])
{
    uint32_t x[16];
    memcpy(x, B, 64);
    for (int i = 0; i < 8; i += 2) {
        x[4] ^= Ror32(x[0] + x[12], 7);  x[8] ^= Ror32(x[4] + x[0], 9);
        x[12] ^= Ror32(x[8] + x[4], 13); x[0] ^= Ror32(x[12] + x[8], 18);
        x[9] ^= Ror32(x[5] + x[1], 7);   x[13] ^= Ror32(x[9] + x[5], 9);
        x[1] ^= Ror32(x[13] + x[9], 13); x[5] ^= Ror32(x[1] + x[13], 18);
        x[14] ^= Ror32(x[10] + x[6], 7); x[2] ^= Ror32(x[14] + x[10], 9);
        x[6] ^= Ror32(x[2] + x[14], 13); x[10] ^= Ror32(x[6] + x[2], 18);
        x[3] ^= Ror32(x[15] + x[11], 7); x[7] ^= Ror32(x[3] + x[15], 9);
        x[11] ^= Ror32(x[7] + x[3], 13); x[15] ^= Ror32(x[11] + x[7], 18);
        x[1] ^= Ror32(x[0] + x[3], 7);   x[2] ^= Ror32(x[1] + x[0], 9);
        x[3] ^= Ror32(x[2] + x[1], 13);  x[0] ^= Ror32(x[3] + x[2], 18);
        x[6] ^= Ror32(x[5] + x[4], 7);   x[7] ^= Ror32(x[6] + x[5], 9);
        x[4] ^= Ror32(x[7] + x[6], 13);  x[5] ^= Ror32(x[4] + x[7], 18);
        x[11] ^= Ror32(x[10] + x[9], 7); x[8] ^= Ror32(x[11] + x[10], 9);
        x[9] ^= Ror32(x[8] + x[11], 13); x[10] ^= Ror32(x[9] + x[8], 18);
        x[12] ^= Ror32(x[15] + x[14], 7);x[13] ^= Ror32(x[12] + x[15], 9);
        x[14] ^= Ror32(x[13] + x[12], 13);x[15] ^= Ror32(x[14] + x[13], 18);
    }
    for (int i = 0; i < 16; ++i) B[i] += x[i];
}

static void BlockMix(uint32_t* B, size_t r)
{
    uint32_t X[16];
    memcpy(X, &B[(2 * r - 1) * 16], 64);
    std::vector<uint32_t> Y(32 * r);
    for (size_t i = 0; i < 2 * r; ++i) {
        for (int j = 0; j < 16; ++j) X[j] ^= B[i * 16 + j];
        Salsa20_8(X);
        memcpy(&Y[i * 16], X, 64);
    }
    for (size_t i = 0; i < r; ++i) memcpy(&B[i * 16], &Y[i * 2 * 16], 64);
    for (size_t i = 0; i < r; ++i) memcpy(&B[(r + i) * 16], &Y[(i * 2 + 1) * 16], 64);
}

// PBKDF2-HMAC-SHA256
static void HMAC_SHA256(const unsigned char* key, size_t keylen, const unsigned char* data, size_t datalen, unsigned char out[32])
{
    CHMAC_SHA256(key, keylen).Write(data, datalen).Finalize(out);
}

static void PBKDF2(const unsigned char* pass, size_t passlen, const unsigned char* salt, size_t saltlen,
                   uint32_t c, unsigned char* out, size_t dkLen)
{
    unsigned char U[32], T[32];
    uint32_t block = 1;
    size_t offset = 0;
    while (offset < dkLen) {
        unsigned char ibuf[4] = {uint8_t(block >> 24), uint8_t(block >> 16), uint8_t(block >> 8), uint8_t(block)};
        std::vector<unsigned char> msg(salt, salt + saltlen);
        msg.insert(msg.end(), ibuf, ibuf + 4);
        HMAC_SHA256(pass, passlen, msg.data(), msg.size(), U);
        memcpy(T, U, 32);
        for (uint32_t i = 1; i < c; ++i) {
            HMAC_SHA256(pass, passlen, U, 32, U);
            for (int j = 0; j < 32; ++j) T[j] ^= U[j];
        }
        size_t n = std::min(dkLen - offset, size_t(32));
        memcpy(out + offset, T, n);
        offset += n;
        ++block;
    }
}

static void Scrypt(const unsigned char* pass, size_t passlen, const unsigned char* salt, size_t saltlen,
                   uint32_t N, uint32_t r, uint32_t p, unsigned char* out, size_t dkLen)
{
    const size_t mfLen = 128 * r;
    std::vector<unsigned char> B(mfLen * p);
    PBKDF2(pass, passlen, salt, saltlen, 1, B.data(), B.size());
    std::vector<uint32_t> V(32 * r * N);
    std::vector<uint32_t> XY(64 * r);
    for (uint32_t i = 0; i < p; ++i) {
        uint32_t* X = XY.data();
        memcpy(X, B.data() + i * mfLen, mfLen);
        for (uint32_t n = 0; n < N; ++n) {
            memcpy(V.data() + n * 32 * r, X, mfLen);
            BlockMix(X, r);
        }
        for (uint32_t n = 0; n < N; ++n) {
            uint32_t j = X[(2 * r - 1) * 16] & (N - 1);
            for (size_t k = 0; k < 32 * r; ++k) X[k] ^= V[j * 32 * r + k];
            BlockMix(X, r);
        }
        memcpy(B.data() + i * mfLen, X, mfLen);
    }
    PBKDF2(pass, passlen, B.data(), B.size(), 1, out, dkLen);
}

static std::string AddressForKey(const CKey& key, bool wpkh)
{
    const CPubKey pub = key.GetPubKey();
    if (wpkh) return EncodeDestination(WitnessV0KeyHash(pub.GetID()));
    return EncodeDestination(PKHash(pub.GetID()));
}

static void FillMaterial(FluxKeyMaterial& out)
{
    out.wif = EncodeSecret(out.key);
    out.addr_wpkh = AddressForKey(out.key, true);
    out.addr_pkh = AddressForKey(out.key, false);
}

static bool SignTx(const FluxKeyMaterial& km, CMutableTransaction& mtx, const std::vector<FluxUtxo>& utxos, std::string& error)
{
    FillableSigningProvider store;
    store.AddKey(km.key);
    store.AddKeyPubKey(km.key, km.key.GetPubKey());
    for (size_t i = 0; i < mtx.vin.size(); ++i) {
        SignatureData sigdata;
        if (!ProduceSignature(store, MutableTransactionSignatureCreator(mtx, i, utxos[i].amount, SIGHASH_ALL),
                              utxos[i].script, sigdata)) {
            error = "Failed to sign input";
            return false;
        }
        UpdateInput(mtx.vin[i], sigdata);
    }
    return true;
}

} // namespace

bool FluxGenerateKey(FluxKeyMaterial& out)
{
    out.key.MakeNewKey(/*fCompressed=*/true);
    if (!out.key.IsValid()) return false;
    FillMaterial(out);
    return true;
}

bool FluxEncryptBIP38(const CKey& key, const std::string& password, std::string& out, std::string& error)
{
    if (!key.IsValid() || password.empty()) {
        error = "Key and password required";
        return false;
    }
    const std::string addr = AddressForKey(key, false);
    uint256 hash;
    CSHA256().Write((const unsigned char*)addr.data(), addr.size()).Finalize(hash.begin());
    CSHA256().Write(hash.begin(), 32).Finalize(hash.begin());
    unsigned char derived[64];
    Scrypt((const unsigned char*)password.data(), password.size(), hash.begin(), 4, 16384, 8, 8, derived, 64);
    unsigned char buf1[16], buf2[16];
    const unsigned char* priv = UCharCast(key.data());
    for (int i = 0; i < 16; ++i) {
        buf1[i] = priv[i] ^ derived[i];
        buf2[i] = priv[16 + i] ^ derived[16 + i];
    }
    unsigned char enc1[16], enc2[16];
    AES256Encrypt enc(derived + 32);
    enc.Encrypt(enc1, buf1);
    enc.Encrypt(enc2, buf2);
    std::vector<unsigned char> payload;
    payload.push_back(0x01);
    payload.push_back(0x42);
    payload.push_back(key.IsCompressed() ? 0xE0 : 0xC0);
    payload.insert(payload.end(), hash.begin(), hash.begin() + 4);
    payload.insert(payload.end(), enc1, enc1 + 16);
    payload.insert(payload.end(), enc2, enc2 + 16);
    out = EncodeBase58Check(payload);
    return true;
}

bool FluxParseKey(const std::string& secret, const std::string& password, FluxKeyMaterial& out, std::string& error)
{
    std::string s = secret;
    while (!s.empty() && (s.back() == '\n' || s.back() == '\r' || s.back() == ' ')) s.pop_back();
    if (s.rfind("6P", 0) == 0) {
        if (password.empty()) {
            error = "BIP38 password required";
            return false;
        }
        std::vector<unsigned char> payload;
        if (!DecodeBase58Check(s, payload, 39) || payload.size() != 39 || payload[0] != 0x01 || payload[1] != 0x42) {
            error = "Not a non-EC-multiplied BIP38 key";
            return false;
        }
        const bool compressed = (payload[2] & 0x20) != 0;
        unsigned char derived[64];
        Scrypt((const unsigned char*)password.data(), password.size(), payload.data() + 3, 4, 16384, 8, 8, derived, 64);
        unsigned char dec1[16], dec2[16], priv[32];
        AES256Decrypt dec(derived + 32);
        dec.Decrypt(dec1, payload.data() + 7);
        dec.Decrypt(dec2, payload.data() + 23);
        for (int i = 0; i < 16; ++i) {
            priv[i] = dec1[i] ^ derived[i];
            priv[16 + i] = dec2[i] ^ derived[16 + i];
        }
        out.key.Set(priv, priv + 32, compressed);
        memory_cleanse(priv, 32);
        if (!out.key.IsValid()) {
            error = "BIP38 decrypt produced an invalid key (wrong password?)";
            return false;
        }
        FillMaterial(out);
        return true;
    }
    out.key = DecodeSecret(s);
    if (!out.key.IsValid()) {
        error = "Invalid WIF private key";
        return false;
    }
    FillMaterial(out);
    return true;
}

bool FluxScanUtxos(interfaces::Node& node, const FluxKeyMaterial& km, std::vector<FluxUtxo>& out, std::string& error)
{
    UniValue desc(UniValue::VARR);
    desc.push_back(std::string("addr(") + km.addr_wpkh + ")");
    desc.push_back(std::string("addr(") + km.addr_pkh + ")");
    UniValue params(UniValue::VARR);
    params.push_back("start");
    params.push_back(desc);
    UniValue result;
    if (!FluxRpc(node, "scantxoutset", params, result, error)) return false;
    out.clear();
    if (!result.isObject() || !result.exists("unspents")) return true;
    for (const UniValue& u : result["unspents"].getValues()) {
        FluxUtxo x;
        x.txid = Txid::FromHex(u["txid"].get_str()).value_or(Txid());
        x.vout = static_cast<uint32_t>(u["vout"].getInt<int>());
        if (u["amount"].isNum()) {
            x.amount = static_cast<CAmount>(llround(u["amount"].get_real() * COIN));
        } else if (u["amount"].isStr()) {
            x.amount = static_cast<CAmount>(llround(std::stod(u["amount"].get_str()) * COIN));
        }
        const auto raw = TryParseHex<unsigned char>(u["scriptPubKey"].get_str());
        if (!raw) continue;
        x.script = CScript(raw->begin(), raw->end());
        out.push_back(std::move(x));
    }
    return true;
}

bool FluxBuildSweep(const FluxKeyMaterial& km, const std::vector<FluxUtxo>& utxos, const std::string& dest,
                    CAmount fee_rate_sat_vb, std::string& hex, CAmount& send_amount, std::string& error)
{
    if (utxos.empty()) {
        error = "No coins found for this key";
        return false;
    }
    CTxDestination d = DecodeDestination(dest);
    if (!IsValidDestination(d)) {
        error = "Invalid destination address";
        return false;
    }
    CAmount total = 0;
    CMutableTransaction mtx;
        mtx.version = 2;
    for (const auto& u : utxos) {
        mtx.vin.emplace_back(COutPoint(u.txid, u.vout));
        total += u.amount;
    }
    const int64_t vsize = 10 + int64_t(utxos.size()) * 68 + 31;
    const CAmount fee = std::max<CAmount>(fee_rate_sat_vb * vsize, 200);
    send_amount = total - fee;
    if (send_amount <= 0) {
        error = "Balance too small to cover the fee";
        return false;
    }
    mtx.vout.emplace_back(send_amount, GetScriptForDestination(d));
    if (!SignTx(km, mtx, utxos, error)) return false;
    hex = EncodeHexTx(CTransaction(mtx));
    return true;
}

bool FluxBuildEmbed(const FluxKeyMaterial& km, const std::vector<FluxUtxo>& utxos, const std::string& change_dest,
                    const std::vector<unsigned char>& data, CAmount fee_rate_sat_vb, std::string& hex, std::string& error)
{
    if (data.empty() || data.size() > 80) {
        error = "Embed data must be 1–80 bytes";
        return false;
    }
    if (utxos.empty()) {
        error = "No coins found for this key";
        return false;
    }
    CTxDestination d = DecodeDestination(change_dest);
    if (!IsValidDestination(d)) {
        error = "Invalid change address";
        return false;
    }
    CAmount total = 0;
    CMutableTransaction mtx;
        mtx.version = 2;
    for (const auto& u : utxos) {
        mtx.vin.emplace_back(COutPoint(u.txid, u.vout));
        total += u.amount;
    }
    CScript opreturn;
    opreturn << OP_RETURN << data;
    const int64_t vsize = 10 + int64_t(utxos.size()) * 68 + 31 + 11 + int64_t(data.size());
    const CAmount fee = std::max<CAmount>(fee_rate_sat_vb * vsize, 200);
    const CAmount change = total - fee;
    if (change < 546) {
        error = "Balance too small to embed and pay the fee";
        return false;
    }
    mtx.vout.emplace_back(0, opreturn);
    mtx.vout.emplace_back(change, GetScriptForDestination(d));
    if (!SignTx(km, mtx, utxos, error)) return false;
    hex = EncodeHexTx(CTransaction(mtx));
    return true;
}

std::string FluxClassifyTx(const CTransaction& tx)
{
    const std::string hex = EncodeHexTx(tx);
    if (hex.find("6f7264") != std::string::npos) return "inscription";
    for (const auto& out : tx.vout) {
        if (!out.scriptPubKey.empty() && out.scriptPubKey[0] == OP_RETURN) return "op_return";
    }
    if (tx.nLockTime == 21) return "parasite";
    return "monetary";
}

std::string FluxClassifyRawTx(const UniValue& tx)
{
    const std::string blob = tx.write();
    if (blob.find("6f7264") != std::string::npos || blob.find("\"ord\"") != std::string::npos) return "inscription";
    if (tx.exists("vout") && tx["vout"].isArray()) {
        for (const UniValue& v : tx["vout"].getValues()) {
            if (!v.isObject() || !v.exists("scriptPubKey")) continue;
            const UniValue& spk = v["scriptPubKey"];
            const std::string type = spk.exists("type") ? spk["type"].get_str() : "";
            const std::string asm_ = spk.exists("asm") ? spk["asm"].get_str() : "";
            if (type == "nulldata" || asm_.rfind("OP_RETURN", 0) == 0) return "op_return";
        }
    }
    if (tx.exists("locktime") && tx["locktime"].isNum() && tx["locktime"].getInt<int64_t>() == 21) return "parasite";
    return "monetary";
}
