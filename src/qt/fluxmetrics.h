// Copyright (c) 2025-2026 The Bitcoin Flux developers
// Distributed under the MIT software license, see the accompanying
// file COPYING or http://www.opensource.org/licenses/mit-license.php.

#ifndef BITCOIN_QT_FLUXMETRICS_H
#define BITCOIN_QT_FLUXMETRICS_H

#include <QObject>
#include <QVector>
#include <QDateTime>

class ClientModel;

struct FluxMetricSample {
    qint64 ts{0};
    int height{0};
    int peers{0};
    size_t mempool{0};
    double fee_sat_vb{0};
    double difficulty{0};
    double hashrate{0};
    qint64 bytes_recv{0};
    qint64 bytes_sent{0};
};

class FluxMetrics : public QObject
{
    Q_OBJECT
public:
    static FluxMetrics& instance();
    void bind(ClientModel* model);
    void sampleNow();
    const QVector<FluxMetricSample>& samples() const { return m_samples; }

Q_SIGNALS:
    void updated();

private:
    explicit FluxMetrics(QObject* parent = nullptr);
    void load();
    void saveLast();

    ClientModel* m_model{nullptr};
    QVector<FluxMetricSample> m_samples;
    QString m_path;
};

#endif // BITCOIN_QT_FLUXMETRICS_H
