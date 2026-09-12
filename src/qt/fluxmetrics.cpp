// Copyright (c) 2025-2026 The Bitcoin Flux developers
// Distributed under the MIT software license, see the accompanying
// file COPYING or http://www.opensource.org/licenses/mit-license.php.

#include <qt/fluxmetrics.h>
#include <qt/clientmodel.h>
#include <qt/fluxrpc.h>

#include <interfaces/node.h>

#include <QFile>
#include <QTextStream>
#include <QTimer>

#include <univalue.h>

static constexpr int MAX_SAMPLES = 2000;

FluxMetrics& FluxMetrics::instance()
{
    static FluxMetrics g;
    return g;
}

FluxMetrics::FluxMetrics(QObject* parent) : QObject(parent)
{
    auto* t = new QTimer(this);
    t->setInterval(30'000);
    connect(t, &QTimer::timeout, this, &FluxMetrics::sampleNow);
    t->start();
}

void FluxMetrics::bind(ClientModel* model)
{
    m_model = model;
    if (model) {
        m_path = model->dataDir() + QStringLiteral("/flux-metrics.jsonl");
        load();
        sampleNow();
    }
}

void FluxMetrics::load()
{
    m_samples.clear();
    QFile f(m_path);
    if (!f.open(QFile::ReadOnly | QFile::Text)) return;
    while (!f.atEnd()) {
        const QByteArray line = f.readLine().trimmed();
        if (line.isEmpty()) continue;
        UniValue v;
        if (!v.read(line.toStdString())) continue;
        FluxMetricSample s;
        s.ts = v["ts"].getInt<int64_t>();
        s.height = v["height"].getInt<int>();
        s.peers = v["peers"].getInt<int>();
        s.mempool = static_cast<size_t>(v["mempool"].getInt<int64_t>());
        s.fee_sat_vb = v["fee"].get_real();
        s.difficulty = v["diff"].get_real();
        s.hashrate = v["hash"].get_real();
        s.bytes_recv = v["rx"].getInt<int64_t>();
        s.bytes_sent = v["tx"].getInt<int64_t>();
        m_samples.push_back(s);
    }
    if (m_samples.size() > MAX_SAMPLES) {
        m_samples = m_samples.mid(m_samples.size() - MAX_SAMPLES);
    }
}

void FluxMetrics::saveLast()
{
    if (m_path.isEmpty() || m_samples.isEmpty()) return;
    QFile f(m_path);
    if (m_samples.size() >= MAX_SAMPLES) {
        if (!f.open(QFile::WriteOnly | QFile::Text | QFile::Truncate)) return;
        QTextStream out(&f);
        const int start = qMax(0, int(m_samples.size()) - MAX_SAMPLES);
        for (int i = start; i < m_samples.size(); ++i) {
            const auto& s = m_samples[i];
            out << QString("{\"ts\":%1,\"height\":%2,\"peers\":%3,\"mempool\":%4,\"fee\":%5,\"diff\":%6,\"hash\":%7,\"rx\":%8,\"tx\":%9}\n")
                       .arg(s.ts)
                       .arg(s.height)
                       .arg(s.peers)
                       .arg(qulonglong(s.mempool))
                       .arg(s.fee_sat_vb, 0, 'f', 2)
                       .arg(s.difficulty, 0, 'f', 4)
                       .arg(s.hashrate, 0, 'g', 6)
                       .arg(s.bytes_recv)
                       .arg(s.bytes_sent);
        }
        return;
    }
    if (!f.open(QFile::Append | QFile::Text)) return;
    const auto& s = m_samples.last();
    QTextStream out(&f);
    out << QString("{\"ts\":%1,\"height\":%2,\"peers\":%3,\"mempool\":%4,\"fee\":%5,\"diff\":%6,\"hash\":%7,\"rx\":%8,\"tx\":%9}\n")
               .arg(s.ts)
               .arg(s.height)
               .arg(s.peers)
               .arg(qulonglong(s.mempool))
               .arg(s.fee_sat_vb, 0, 'f', 2)
               .arg(s.difficulty, 0, 'f', 4)
               .arg(s.hashrate, 0, 'g', 6)
               .arg(s.bytes_recv)
               .arg(s.bytes_sent);
}

void FluxMetrics::sampleNow()
{
    if (!m_model) return;
    FluxMetricSample s;
    s.ts = QDateTime::currentSecsSinceEpoch();
    s.height = m_model->getNumBlocks();
    s.peers = m_model->getNumConnections();
    s.mempool = m_model->node().getMempoolSize();
    s.bytes_recv = static_cast<qint64>(m_model->node().getTotalBytesRecv());
    s.bytes_sent = static_cast<qint64>(m_model->node().getTotalBytesSent());

    UniValue r;
    std::string err;
    UniValue one(UniValue::VARR);
    one.push_back(1);
    if (FluxRpc(m_model->node(), "estimatesmartfee", one, r, err) && r.isObject() && r.exists("feerate")) {
        s.fee_sat_vb = r["feerate"].get_real() * 1e8 / 1000.0;
    }
    UniValue empty(UniValue::VARR);
    if (FluxRpc(m_model->node(), "getblockchaininfo", empty, r, err) && r.isObject()) {
        if (r.exists("difficulty")) s.difficulty = r["difficulty"].get_real();
    }
    if (FluxRpc(m_model->node(), "getnetworkhashps", empty, r, err) && r.isNum()) {
        s.hashrate = r.get_real();
    }

    m_samples.push_back(s);
    if (m_samples.size() > MAX_SAMPLES) m_samples.remove(0, m_samples.size() - MAX_SAMPLES);
    saveLast();
    Q_EMIT updated();
}
