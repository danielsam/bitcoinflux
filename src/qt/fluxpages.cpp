// Copyright (c) 2025-2026 The Bitcoin Flux developers
// Distributed under the MIT software license, see the accompanying
// file COPYING or http://www.opensource.org/licenses/mit-license.php.

#include <qt/fluxpages.h>

#include <qt/clientmodel.h>
#include <qt/fluxcrypto.h>
#include <qt/fluxmetrics.h>
#include <qt/fluxrpc.h>
#include <qt/guiconstants.h>
#include <qt/optionsmodel.h>
#include <qt/qrimagewidget.h>

#include <common/args.h>
#include <interfaces/node.h>
#include <sync.h>
#include <txmempool.h>
#include <univalue.h>

#include <QAbstractItemView>
#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QFormLayout>
#include <QGridLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QPainter>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QShowEvent>
#include <QSpinBox>
#include <QTableWidget>
#include <QVBoxLayout>

#include <algorithm>

namespace {

QLabel* FluxHeading(const QString& text, QWidget* parent)
{
    auto* l = new QLabel(text, parent);
    QFont f = l->font();
    f.setPointSize(f.pointSize() + 5);
    f.setBold(true);
    l->setFont(f);
    l->setObjectName(QStringLiteral("fluxGold"));
    return l;
}

QLabel* FluxMuted(const QString& text, QWidget* parent)
{
    auto* l = new QLabel(text, parent);
    l->setObjectName(QStringLiteral("fluxMuted"));
    l->setWordWrap(true);
    return l;
}

QString HexInput(const QPlainTextEdit* edit)
{
    return edit->toPlainText().simplified().remove(QLatin1Char(' ')).remove(QLatin1Char('\n'));
}

bool RpcOrStatus(ClientModel* client, const std::string& method, const UniValue& params, UniValue& result, QLabel* status)
{
    if (!client) {
        if (status) status->setText(QObject::tr("Node is not ready."));
        return false;
    }
    std::string err;
    if (!FluxRpc(client->node(), method, params, result, err)) {
        if (status) status->setText(QString::fromStdString(err));
        return false;
    }
    return true;
}

class FluxSparkline : public QWidget
{
public:
    explicit FluxSparkline(QWidget* parent = nullptr) : QWidget(parent)
    {
        setMinimumHeight(220);
    }
    void setSeries(const QVector<QVector<double>>& series, const QStringList& names)
    {
        m_series = series;
        m_names = names;
        update();
    }

protected:
    void paintEvent(QPaintEvent*) override
    {
        QPainter p(this);
        p.fillRect(rect(), QColor(0x10, 0x13, 0x1b));
        p.setRenderHint(QPainter::Antialiasing);
        const QColor colors[] = {QColor(0xf0, 0xb4, 0x29), QColor(0x3a, 0xa0, 0xff), QColor(0x5ad4a8), QColor(0xe8, 0x7d, 0x6b)};
        const int n = m_series.size();
        if (n == 0) return;
        const int rows = (n + 1) / 2;
        const int cols = n > 1 ? 2 : 1;
        for (int i = 0; i < n; ++i) {
            const int r = i / cols;
            const int c = i % cols;
            QRect plot(c * width() / cols + 8, r * height() / rows + 8, width() / cols - 16, height() / rows - 16);
            p.setPen(QColor(0x8b, 0x95, 0xab));
            p.drawText(plot.adjusted(4, 0, 0, 0), Qt::AlignLeft | Qt::AlignTop, i < m_names.size() ? m_names[i] : QString());
            const auto& d = m_series[i];
            if (d.size() < 2) continue;
            double mn = *std::min_element(d.begin(), d.end());
            double mx = *std::max_element(d.begin(), d.end());
            if (mx <= mn) mx = mn + 1;
            QPolygonF line;
            for (int x = 0; x < d.size(); ++x) {
                const double nx = plot.left() + (plot.width() - 1) * double(x) / double(d.size() - 1);
                const double ny = plot.bottom() - (plot.height() - 22) * (d[x] - mn) / (mx - mn);
                line << QPointF(nx, ny);
            }
            p.setPen(QPen(colors[i % 4], 2));
            p.drawPolyline(line);
        }
    }

private:
    QVector<QVector<double>> m_series;
    QStringList m_names;
};

} // namespace

FluxDashboardPage::FluxDashboardPage(QWidget* parent) : QWidget(parent)
{
    auto* layout = new QVBoxLayout(this);
    layout->addWidget(FluxHeading(tr("Dashboard"), this));
    layout->addWidget(FluxMuted(tr("This window is the node. Use a new datadir — do not open a datadir that a running bitcoind already has locked."), this));
    auto* grid = new QGridLayout();
    auto addTile = [&](int row, int col, const QString& title, QLabel*& value) {
        auto* box = new QGroupBox(title, this);
        auto* lay = new QVBoxLayout(box);
        value = new QLabel(QStringLiteral("—"), box);
        QFont f = value->font();
        f.setPointSize(f.pointSize() + 4);
        f.setBold(true);
        value->setFont(f);
        lay->addWidget(value);
        grid->addWidget(box, row, col);
    };
    addTile(0, 0, tr("Height"), m_height);
    addTile(0, 1, tr("Peers"), m_peers);
    addTile(0, 2, tr("Mempool"), m_mempool);
    addTile(1, 0, tr("Fee (sat/vB)"), m_fee);
    addTile(1, 1, tr("Sync"), m_ibd);
    addTile(1, 2, tr("Difficulty"), m_diff);
    addTile(2, 0, tr("Network hashrate"), m_hash);
    layout->addLayout(grid);
    layout->addStretch();
}

void FluxDashboardPage::setClientModel(ClientModel* model)
{
    if (m_client) {
        disconnect(m_client, &ClientModel::numBlocksChanged, this, &FluxDashboardPage::refresh);
        disconnect(m_client, &ClientModel::numConnectionsChanged, this, &FluxDashboardPage::refresh);
        disconnect(&FluxMetrics::instance(), &FluxMetrics::updated, this, &FluxDashboardPage::refresh);
    }
    m_client = model;
    if (m_client) {
        connect(m_client, &ClientModel::numBlocksChanged, this, &FluxDashboardPage::refresh);
        connect(m_client, &ClientModel::numConnectionsChanged, this, &FluxDashboardPage::refresh);
        connect(&FluxMetrics::instance(), &FluxMetrics::updated, this, &FluxDashboardPage::refresh);
    }
    refresh();
}

void FluxDashboardPage::refresh()
{
    if (!m_client) return;
    m_height->setText(QString::number(m_client->getNumBlocks()));
    m_peers->setText(QString::number(m_client->getNumConnections()));
    m_mempool->setText(QString::number(qulonglong(m_client->node().getMempoolSize())));
    const bool ibd = m_client->node().isInitialBlockDownload();
    const double prog = m_client->node().getVerificationProgress();
    m_ibd->setText(ibd ? tr("IBD %1%").arg(QString::number(prog * 100.0, 'f', 2)) : tr("Synced"));
    const auto& samples = FluxMetrics::instance().samples();
    if (!samples.isEmpty()) {
        const auto& s = samples.last();
        m_fee->setText(QString::number(s.fee_sat_vb, 'f', 2));
        m_diff->setText(QString::number(s.difficulty, 'g', 6));
        m_hash->setText(QString::number(s.hashrate, 'g', 6));
    }
}

void FluxDashboardPage::showEvent(QShowEvent* e)
{
    QWidget::showEvent(e);
    refresh();
}

FluxAnalyticsPage::FluxAnalyticsPage(QWidget* parent) : QWidget(parent)
{
    auto* layout = new QVBoxLayout(this);
    layout->addWidget(FluxHeading(tr("Analytics"), this));
    layout->addWidget(FluxMuted(tr("Local ring buffer written to flux-metrics.jsonl in this client’s datadir (not MariaDB)."), this));
    auto* chart = new FluxSparkline(this);
    m_chart = chart;
    layout->addWidget(chart, 1);
}

void FluxAnalyticsPage::setClientModel(ClientModel* model)
{
    if (m_client) {
        disconnect(&FluxMetrics::instance(), &FluxMetrics::updated, this, &FluxAnalyticsPage::refresh);
    }
    m_client = model;
    if (m_client) {
        connect(&FluxMetrics::instance(), &FluxMetrics::updated, this, &FluxAnalyticsPage::refresh);
    }
    refresh();
}

void FluxAnalyticsPage::refresh()
{
    QVector<double> height, peers, mempool, fee;
    for (const auto& s : FluxMetrics::instance().samples()) {
        height.push_back(s.height);
        peers.push_back(s.peers);
        mempool.push_back(double(s.mempool));
        fee.push_back(s.fee_sat_vb);
    }
    static_cast<FluxSparkline*>(m_chart)->setSeries(
        {height, peers, mempool, fee},
        {tr("Height"), tr("Peers"), tr("Mempool count"), tr("Fee sat/vB")});
}

void FluxAnalyticsPage::showEvent(QShowEvent* e)
{
    QWidget::showEvent(e);
    refresh();
}

FluxPolicyPage::FluxPolicyPage(QWidget* parent) : QWidget(parent)
{
    auto* layout = new QVBoxLayout(this);
    layout->addWidget(FluxHeading(tr("Policy"), this));
    layout->addWidget(FluxMuted(tr("Live mempool policy. Datadir, RPC, ZMQ, and txindex are not changed from this page."), this));

    m_preset = new QComboBox(this);
    m_preset->addItem(tr("Open"), QStringLiteral("open"));
    m_preset->addItem(tr("Standard"), QStringLiteral("standard"));
    m_preset->addItem(tr("Economic"), QStringLiteral("economic"));
    m_preset->addItem(tr("Custom"), QStringLiteral("custom"));
    connect(m_preset, qOverload<int>(&QComboBox::currentIndexChanged), this, &FluxPolicyPage::applyPreset);

    auto* form = new QFormLayout();
    form->addRow(tr("Preset"), m_preset);
    auto addCheck = [&](QCheckBox*& box, const QString& label) {
        box = new QCheckBox(label, this);
        form->addRow(box);
    };
    addCheck(m_reject_parasites, tr("Reject parasites (CAT-21)"));
    addCheck(m_reject_tokens, tr("Reject tokens (Runes / OLGA)"));
    addCheck(m_datacarrier, tr("Relay OP_RETURN / data carrier"));
    m_datacarriersize = new QSpinBox(this);
    m_datacarriersize->setRange(0, 100000);
    form->addRow(tr("Data carrier size (bytes)"), m_datacarriersize);
    addCheck(m_datacarrierfullcount, tr("Count all data-carrier methods"));
    addCheck(m_acceptnonstd, tr("Accept non-standard data carrier"));
    addCheck(m_permitbaremultisig, tr("Permit bare multisig"));
    addCheck(m_permitbarepubkey, tr("Permit bare pubkey"));
    addCheck(m_subdust, tr("Sub-dust fee penalty"));
    m_spkreuse = new QComboBox(this);
    m_spkreuse->addItem(tr("Allow"), QStringLiteral("allow"));
    m_spkreuse->addItem(tr("Conflict"), QStringLiteral("conflict"));
    form->addRow(tr("Script reuse in mempool"), m_spkreuse);
    addCheck(m_fullrbf, tr("Full RBF"));
    layout->addLayout(form);

    auto* row = new QHBoxLayout();
    auto* apply = new QPushButton(tr("Apply policy"), this);
    auto* reload = new QPushButton(tr("Reload"), this);
    reload->setObjectName(QStringLiteral("fluxSecondary"));
    connect(apply, &QPushButton::clicked, this, &FluxPolicyPage::applyPolicy);
    connect(reload, &QPushButton::clicked, this, &FluxPolicyPage::loadFromNode);
    row->addWidget(apply);
    row->addWidget(reload);
    row->addStretch();
    layout->addLayout(row);
    m_status = FluxMuted(QString(), this);
    layout->addWidget(m_status);
    layout->addStretch();
}

void FluxPolicyPage::setClientModel(ClientModel* model)
{
    m_client = model;
    loadFromNode();
}

void FluxPolicyPage::loadFromNode()
{
    if (!m_client || !m_client->getOptionsModel()) return;
    OptionsModel* om = m_client->getOptionsModel();
    m_reject_parasites->setChecked(om->getOption(OptionsModel::rejectparasites).toBool());
    m_reject_tokens->setChecked(om->getOption(OptionsModel::rejecttokens).toBool());
    const int carrier = om->getOption(OptionsModel::datacarriersize).toInt();
    m_datacarrier->setChecked(carrier > 0);
    m_datacarriersize->setValue(carrier > 0 ? carrier : 83);
    m_datacarrierfullcount->setChecked(m_client->node().mempool().m_opts.datacarrier_fullcount);
    m_acceptnonstd->setChecked(!om->getOption(OptionsModel::rejectnonstddatacarrier).toBool());
    m_permitbaremultisig->setChecked(!om->getOption(OptionsModel::rejectbaremultisig).toBool());
    m_permitbarepubkey->setChecked(!om->getOption(OptionsModel::rejectbarepubkey).toBool());
    m_subdust->setChecked(om->getOption(OptionsModel::subdustfeepenalty).toBool());
    m_spkreuse->setCurrentIndex(om->getOption(OptionsModel::rejectspkreuse).toBool() ? 1 : 0);
    const QString rbf = om->getOption(OptionsModel::mempoolreplacement).toString();
    m_fullrbf->setChecked(rbf == QLatin1String("fee,-optin"));
}

void FluxPolicyPage::applyPreset(int index)
{
    const QString id = m_preset->itemData(index).toString();
    if (id == QLatin1String("custom")) return;
    const bool open = id == QLatin1String("open");
    const bool economic = id == QLatin1String("economic");
    m_reject_parasites->setChecked(!open);
    m_reject_tokens->setChecked(economic);
    m_datacarrier->setChecked(true);
    m_datacarriersize->setValue(open ? 100000 : 83);
    m_datacarrierfullcount->setChecked(!open);
    m_acceptnonstd->setChecked(open);
    m_permitbaremultisig->setChecked(open);
    m_permitbarepubkey->setChecked(open);
    m_subdust->setChecked(!open);
    m_spkreuse->setCurrentIndex(economic ? 1 : 0);
    m_fullrbf->setChecked(true);
}

void FluxPolicyPage::applyPolicy()
{
    if (!m_client || !m_client->getOptionsModel()) return;
    OptionsModel* om = m_client->getOptionsModel();
    UniValue info;
    std::string err;
    UniValue empty(UniValue::VARR);
    int before = 0;
    if (FluxRpc(m_client->node(), "getmempoolinfo", empty, info, err) && info.isObject() && info.exists("size")) {
        before = info["size"].getInt<int>();
    }
    om->setOption(OptionsModel::rejectparasites, m_reject_parasites->isChecked());
    om->setOption(OptionsModel::rejecttokens, m_reject_tokens->isChecked());
    om->setOption(OptionsModel::datacarriersize, m_datacarrier->isChecked() ? m_datacarriersize->value() : 0);
    const bool fullcount = m_datacarrierfullcount->isChecked();
    m_client->node().mempool().m_opts.datacarrier_fullcount = fullcount;
    m_client->node().updateRwSetting("datacarrierfullcount", fullcount);
    gArgs.ModifyRWConfigFile("datacarrierfullcount", fullcount ? "1" : "0");
    om->setOption(OptionsModel::rejectnonstddatacarrier, !m_acceptnonstd->isChecked());
    om->setOption(OptionsModel::rejectbaremultisig, !m_permitbaremultisig->isChecked());
    om->setOption(OptionsModel::rejectbarepubkey, !m_permitbarepubkey->isChecked());
    om->setOption(OptionsModel::subdustfeepenalty, m_subdust->isChecked());
    om->setOption(OptionsModel::rejectspkreuse, m_spkreuse->currentData().toString() == QLatin1String("conflict"));
    om->setOption(OptionsModel::mempoolreplacement, m_fullrbf->isChecked() ? QStringLiteral("fee,-optin") : QStringLiteral("fee,optin"));
    int after = before;
    if (FluxRpc(m_client->node(), "getmempoolinfo", empty, info, err) && info.isObject() && info.exists("size")) {
        after = info["size"].getInt<int>();
    }
    const int evicted = std::max(0, before - after);
    m_status->setText(tr("Applied. Mempool %1 → %2 (%3 evicted). Script-reuse changes need a restart.")
                          .arg(before)
                          .arg(after)
                          .arg(evicted));
}

void FluxPolicyPage::showEvent(QShowEvent* e)
{
    QWidget::showEvent(e);
    loadFromNode();
}

FluxMempoolPage::FluxMempoolPage(QWidget* parent) : QWidget(parent)
{
    auto* layout = new QVBoxLayout(this);
    layout->addWidget(FluxHeading(tr("Mempool"), this));
    auto* row = new QHBoxLayout();
    m_filter = new QComboBox(this);
    m_filter->addItems({tr("All"), tr("monetary"), tr("op_return"), tr("inscription"), tr("parasite")});
    auto* refresh_btn = new QPushButton(tr("Refresh"), this);
    connect(refresh_btn, &QPushButton::clicked, this, &FluxMempoolPage::refresh);
    connect(m_filter, qOverload<int>(&QComboBox::currentIndexChanged), this, &FluxMempoolPage::refresh);
    row->addWidget(new QLabel(tr("Class"), this));
    row->addWidget(m_filter);
    row->addWidget(refresh_btn);
    row->addStretch();
    layout->addLayout(row);
    m_summary = FluxMuted(QString(), this);
    layout->addWidget(m_summary);
    m_table = new QTableWidget(this);
    m_table->setColumnCount(4);
    m_table->setHorizontalHeaderLabels({tr("Txid"), tr("vB"), tr("Fee (sat)"), tr("Class")});
    m_table->horizontalHeader()->setStretchLastSection(true);
    m_table->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_table->setAlternatingRowColors(true);
    layout->addWidget(m_table, 1);
}

void FluxMempoolPage::setClientModel(ClientModel* model)
{
    m_client = model;
}

void FluxMempoolPage::refresh()
{
    m_table->setRowCount(0);
    if (!m_client) return;
    const QString want = m_filter->currentIndex() == 0 ? QString() : m_filter->currentText();
    int counts[4] = {};
    int shown = 0;
    CTxMemPool& pool = m_client->node().mempool();
    LOCK(pool.cs);
    for (const CTxMemPoolEntry& entry : pool.mapTx) {
        const CTransaction& tx = entry.GetTx();
        const std::string cls = FluxClassifyTx(tx);
        if (cls == "monetary") ++counts[0];
        else if (cls == "op_return") ++counts[1];
        else if (cls == "inscription") ++counts[2];
        else ++counts[3];
        if (!want.isEmpty() && want != QString::fromStdString(cls)) continue;
        if (shown >= 500) continue;
        const int row = m_table->rowCount();
        m_table->insertRow(row);
        m_table->setItem(row, 0, new QTableWidgetItem(QString::fromStdString(tx.GetHash().ToString())));
        m_table->setItem(row, 1, new QTableWidgetItem(QString::number(entry.GetTxSize())));
        m_table->setItem(row, 2, new QTableWidgetItem(QString::number(qint64(entry.GetFee()))));
        m_table->setItem(row, 3, new QTableWidgetItem(QString::fromStdString(cls)));
        ++shown;
    }
    m_summary->setText(tr("monetary %1 · op_return %2 · inscription %3 · parasite %4  (showing %5)")
                           .arg(counts[0])
                           .arg(counts[1])
                           .arg(counts[2])
                           .arg(counts[3])
                           .arg(shown));
}

void FluxMempoolPage::showEvent(QShowEvent* e)
{
    QWidget::showEvent(e);
    refresh();
}

FluxDecodePage::FluxDecodePage(QWidget* parent) : QWidget(parent)
{
    auto* layout = new QVBoxLayout(this);
    layout->addWidget(FluxHeading(tr("Decode"), this));
    layout->addWidget(FluxMuted(tr("decoderawtransaction / decodescript via the in-process node."), this));
    m_hex = new QPlainTextEdit(this);
    m_hex->setPlaceholderText(tr("Raw transaction or script hex"));
    m_hex->setMinimumHeight(120);
    layout->addWidget(m_hex);
    auto* row = new QHBoxLayout();
    auto* tx = new QPushButton(tr("Decode transaction"), this);
    auto* script = new QPushButton(tr("Decode script"), this);
    script->setObjectName(QStringLiteral("fluxSecondary"));
    connect(tx, &QPushButton::clicked, this, &FluxDecodePage::decodeTx);
    connect(script, &QPushButton::clicked, this, &FluxDecodePage::decodeScript);
    row->addWidget(tx);
    row->addWidget(script);
    row->addStretch();
    layout->addLayout(row);
    m_out = new QPlainTextEdit(this);
    m_out->setReadOnly(true);
    layout->addWidget(m_out, 1);
}

void FluxDecodePage::setClientModel(ClientModel* model) { m_client = model; }

void FluxDecodePage::decodeTx()
{
    UniValue params(UniValue::VARR);
    params.push_back(HexInput(m_hex).toStdString());
    UniValue result;
    QLabel dummy;
    if (!RpcOrStatus(m_client, "decoderawtransaction", params, result, &dummy)) {
        m_out->setPlainText(dummy.text());
        return;
    }
    QString extra;
    if (result.isObject()) {
        extra = QStringLiteral("\nclass: ") + QString::fromStdString(FluxClassifyRawTx(result));
    }
    m_out->setPlainText(QString::fromStdString(result.write(2)) + extra);
}

void FluxDecodePage::decodeScript()
{
    UniValue params(UniValue::VARR);
    params.push_back(HexInput(m_hex).toStdString());
    UniValue result;
    QLabel dummy;
    if (!RpcOrStatus(m_client, "decodescript", params, result, &dummy)) {
        m_out->setPlainText(dummy.text());
        return;
    }
    m_out->setPlainText(QString::fromStdString(result.write(2)));
}

FluxPublishPage::FluxPublishPage(QWidget* parent) : QWidget(parent)
{
    auto* layout = new QVBoxLayout(this);
    layout->addWidget(FluxHeading(tr("Publish"), this));
    layout->addWidget(FluxMuted(tr("testmempoolaccept and sendrawtransaction. No keys are sent."), this));
    m_hex = new QPlainTextEdit(this);
    m_hex->setPlaceholderText(tr("Signed raw transaction hex"));
    m_hex->setMinimumHeight(120);
    layout->addWidget(m_hex);
    auto* row = new QHBoxLayout();
    auto* test = new QPushButton(tr("Test mempool accept"), this);
    auto* send = new QPushButton(tr("Broadcast"), this);
    test->setObjectName(QStringLiteral("fluxSecondary"));
    connect(test, &QPushButton::clicked, this, &FluxPublishPage::testAccept);
    connect(send, &QPushButton::clicked, this, &FluxPublishPage::broadcast);
    row->addWidget(test);
    row->addWidget(send);
    row->addStretch();
    layout->addLayout(row);
    m_out = new QPlainTextEdit(this);
    m_out->setReadOnly(true);
    layout->addWidget(m_out, 1);
}

void FluxPublishPage::setClientModel(ClientModel* model) { m_client = model; }

void FluxPublishPage::testAccept()
{
    UniValue arr(UniValue::VARR);
    arr.push_back(HexInput(m_hex).toStdString());
    UniValue params(UniValue::VARR);
    params.push_back(arr);
    UniValue result;
    QLabel dummy;
    if (!RpcOrStatus(m_client, "testmempoolaccept", params, result, &dummy)) {
        m_out->setPlainText(dummy.text());
        return;
    }
    m_out->setPlainText(QString::fromStdString(result.write(2)));
}

void FluxPublishPage::broadcast()
{
    UniValue params(UniValue::VARR);
    params.push_back(HexInput(m_hex).toStdString());
    UniValue result;
    QLabel dummy;
    if (!RpcOrStatus(m_client, "sendrawtransaction", params, result, &dummy)) {
        m_out->setPlainText(dummy.text());
        return;
    }
    m_out->setPlainText(result.isStr() ? QString::fromStdString(result.get_str()) : QString::fromStdString(result.write(2)));
}

FluxPaperWalletPage::FluxPaperWalletPage(QWidget* parent) : QWidget(parent)
{
    auto* layout = new QVBoxLayout(this);
    layout->addWidget(FluxHeading(tr("Paper wallet"), this));
    layout->addWidget(FluxMuted(tr("Keys are created and encrypted in this process. They are never sent to the node."), this));
    auto* form = new QFormLayout();
    m_wif = new QLineEdit(this);
    m_wif->setReadOnly(true);
    m_addr = new QLineEdit(this);
    m_addr->setReadOnly(true);
    m_addr_pkh = new QLineEdit(this);
    m_addr_pkh->setReadOnly(true);
    m_password = new QLineEdit(this);
    m_password->setEchoMode(QLineEdit::Password);
    m_bip38 = new QLineEdit(this);
    m_bip38->setReadOnly(true);
    form->addRow(tr("WIF"), m_wif);
    form->addRow(tr("P2WPKH"), m_addr);
    form->addRow(tr("P2PKH"), m_addr_pkh);
    form->addRow(tr("BIP38 password"), m_password);
    form->addRow(tr("BIP38"), m_bip38);
    layout->addLayout(form);
    m_qr = new QRImageWidget(this);
    layout->addWidget(m_qr);
    auto* row = new QHBoxLayout();
    auto* gen = new QPushButton(tr("Generate"), this);
    auto* enc = new QPushButton(tr("Encrypt BIP38"), this);
    enc->setObjectName(QStringLiteral("fluxSecondary"));
    connect(gen, &QPushButton::clicked, this, &FluxPaperWalletPage::generateKey);
    connect(enc, &QPushButton::clicked, this, &FluxPaperWalletPage::encryptKey);
    row->addWidget(gen);
    row->addWidget(enc);
    row->addStretch();
    layout->addLayout(row);
    m_secret_in = new QPlainTextEdit(this);
    m_secret_in->setPlaceholderText(tr("Paste WIF or BIP38 to recover"));
    m_secret_in->setMaximumHeight(80);
    layout->addWidget(m_secret_in);
    auto* rec = new QPushButton(tr("Recover"), this);
    rec->setObjectName(QStringLiteral("fluxSecondary"));
    connect(rec, &QPushButton::clicked, this, &FluxPaperWalletPage::recoverKey);
    layout->addWidget(rec, 0, Qt::AlignLeft);
    m_status = FluxMuted(QString(), this);
    layout->addWidget(m_status);
    layout->addStretch();
}

void FluxPaperWalletPage::setClientModel(ClientModel* model) { m_client = model; }

void FluxPaperWalletPage::generateKey()
{
    FluxKeyMaterial km;
    if (!FluxGenerateKey(km)) {
        m_status->setText(tr("Could not generate a key."));
        return;
    }
    m_wif->setText(QString::fromStdString(km.wif));
    m_addr->setText(QString::fromStdString(km.addr_wpkh));
    m_addr_pkh->setText(QString::fromStdString(km.addr_pkh));
    m_bip38->clear();
    m_qr->setQR(QString::fromStdString(km.addr_wpkh));
    m_status->setText(tr("New key generated in-process."));
}

void FluxPaperWalletPage::recoverKey()
{
    FluxKeyMaterial km;
    std::string err;
    if (!FluxParseKey(m_secret_in->toPlainText().toStdString(), m_password->text().toStdString(), km, err)) {
        m_status->setText(QString::fromStdString(err));
        return;
    }
    m_wif->setText(QString::fromStdString(km.wif));
    m_addr->setText(QString::fromStdString(km.addr_wpkh));
    m_addr_pkh->setText(QString::fromStdString(km.addr_pkh));
    m_qr->setQR(QString::fromStdString(km.addr_wpkh));
    m_status->setText(tr("Recovered in-process. Key was not sent to the node."));
}

void FluxPaperWalletPage::encryptKey()
{
    FluxKeyMaterial km;
    std::string err;
    if (!FluxParseKey(m_wif->text().toStdString(), {}, km, err)) {
        m_status->setText(QString::fromStdString(err));
        return;
    }
    std::string out;
    if (!FluxEncryptBIP38(km.key, m_password->text().toStdString(), out, err)) {
        m_status->setText(QString::fromStdString(err));
        return;
    }
    m_bip38->setText(QString::fromStdString(out));
    m_status->setText(tr("BIP38 ciphertext (non-EC-multiplied). Keep the password offline."));
}

FluxEmbedPage::FluxEmbedPage(QWidget* parent) : QWidget(parent)
{
    auto* layout = new QVBoxLayout(this);
    layout->addWidget(FluxHeading(tr("Embed"), this));
    layout->addWidget(FluxMuted(tr("Signs an OP_RETURN locally. UTXOs come from scantxoutset using addresses only — the private key never leaves this process."), this));
    m_secret = new QPlainTextEdit(this);
    m_secret->setPlaceholderText(tr("WIF or BIP38"));
    m_secret->setMaximumHeight(70);
    m_password = new QLineEdit(this);
    m_password->setEchoMode(QLineEdit::Password);
    m_change = new QLineEdit(this);
    m_change->setPlaceholderText(tr("Change address"));
    m_data = new QPlainTextEdit(this);
    m_data->setPlaceholderText(tr("UTF-8 text (max 80 bytes)"));
    m_data->setMaximumHeight(70);
    m_fee = new QSpinBox(this);
    m_fee->setRange(1, 1000);
    m_fee->setValue(10);
    m_hex = new QPlainTextEdit(this);
    m_hex->setReadOnly(true);
    auto* form = new QFormLayout();
    form->addRow(tr("Key"), m_secret);
    form->addRow(tr("BIP38 password"), m_password);
    form->addRow(tr("Change"), m_change);
    form->addRow(tr("Data"), m_data);
    form->addRow(tr("Fee sat/vB"), m_fee);
    layout->addLayout(form);
    auto* row = new QHBoxLayout();
    auto* build = new QPushButton(tr("Scan and build"), this);
    auto* send = new QPushButton(tr("Broadcast"), this);
    send->setObjectName(QStringLiteral("fluxSecondary"));
    connect(build, &QPushButton::clicked, this, &FluxEmbedPage::scanAndBuild);
    connect(send, &QPushButton::clicked, this, &FluxEmbedPage::broadcast);
    row->addWidget(build);
    row->addWidget(send);
    row->addStretch();
    layout->addLayout(row);
    layout->addWidget(m_hex, 1);
    m_status = FluxMuted(QString(), this);
    layout->addWidget(m_status);
}

void FluxEmbedPage::setClientModel(ClientModel* model) { m_client = model; }

void FluxEmbedPage::scanAndBuild()
{
    if (!m_client) {
        m_status->setText(tr("Node is not ready."));
        return;
    }
    FluxKeyMaterial km;
    std::string err;
    if (!FluxParseKey(m_secret->toPlainText().toStdString(), m_password->text().toStdString(), km, err)) {
        m_status->setText(QString::fromStdString(err));
        return;
    }
    if (m_change->text().isEmpty()) m_change->setText(QString::fromStdString(km.addr_wpkh));
    QApplication::setOverrideCursor(Qt::WaitCursor);
    std::vector<FluxUtxo> utxos;
    const bool scanned = FluxScanUtxos(m_client->node(), km, utxos, err);
    QApplication::restoreOverrideCursor();
    if (!scanned) {
        m_status->setText(QString::fromStdString(err));
        return;
    }
    const QByteArray data = m_data->toPlainText().toUtf8();
    std::vector<unsigned char> bytes(data.begin(), data.end());
    std::string hex;
    if (!FluxBuildEmbed(km, utxos, m_change->text().toStdString(), bytes, m_fee->value(), hex, err)) {
        m_status->setText(QString::fromStdString(err));
        return;
    }
    m_hex->setPlainText(QString::fromStdString(hex));
    m_status->setText(tr("Built locally from %1 UTXO(s). Review, then broadcast.").arg(int(utxos.size())));
}

void FluxEmbedPage::broadcast()
{
    UniValue params(UniValue::VARR);
    params.push_back(HexInput(m_hex).toStdString());
    UniValue result;
    if (!RpcOrStatus(m_client, "sendrawtransaction", params, result, m_status)) return;
    m_status->setText(result.isStr() ? QString::fromStdString(result.get_str()) : QString::fromStdString(result.write(2)));
}

FluxSweepPage::FluxSweepPage(QWidget* parent) : QWidget(parent)
{
    auto* layout = new QVBoxLayout(this);
    layout->addWidget(FluxHeading(tr("Sweep"), this));
    layout->addWidget(FluxMuted(tr("Send every coin controlled by a key to any address without importing the key. File → Sweep private key still imports into a wallet."), this));
    m_secret = new QPlainTextEdit(this);
    m_secret->setPlaceholderText(tr("WIF or BIP38"));
    m_secret->setMaximumHeight(70);
    m_password = new QLineEdit(this);
    m_password->setEchoMode(QLineEdit::Password);
    m_dest = new QLineEdit(this);
    m_dest->setPlaceholderText(tr("Destination address"));
    m_fee = new QSpinBox(this);
    m_fee->setRange(1, 1000);
    m_fee->setValue(10);
    m_hex = new QPlainTextEdit(this);
    m_hex->setReadOnly(true);
    auto* form = new QFormLayout();
    form->addRow(tr("Key"), m_secret);
    form->addRow(tr("BIP38 password"), m_password);
    form->addRow(tr("Destination"), m_dest);
    form->addRow(tr("Fee sat/vB"), m_fee);
    layout->addLayout(form);
    auto* row = new QHBoxLayout();
    auto* build = new QPushButton(tr("Scan and build"), this);
    auto* send = new QPushButton(tr("Broadcast"), this);
    send->setObjectName(QStringLiteral("fluxSecondary"));
    connect(build, &QPushButton::clicked, this, &FluxSweepPage::scanAndBuild);
    connect(send, &QPushButton::clicked, this, &FluxSweepPage::broadcast);
    row->addWidget(build);
    row->addWidget(send);
    row->addStretch();
    layout->addLayout(row);
    layout->addWidget(m_hex, 1);
    m_status = FluxMuted(QString(), this);
    layout->addWidget(m_status);
}

void FluxSweepPage::setClientModel(ClientModel* model) { m_client = model; }

void FluxSweepPage::scanAndBuild()
{
    if (!m_client) {
        m_status->setText(tr("Node is not ready."));
        return;
    }
    FluxKeyMaterial km;
    std::string err;
    if (!FluxParseKey(m_secret->toPlainText().toStdString(), m_password->text().toStdString(), km, err)) {
        m_status->setText(QString::fromStdString(err));
        return;
    }
    QApplication::setOverrideCursor(Qt::WaitCursor);
    std::vector<FluxUtxo> utxos;
    const bool scanned = FluxScanUtxos(m_client->node(), km, utxos, err);
    QApplication::restoreOverrideCursor();
    if (!scanned) {
        m_status->setText(QString::fromStdString(err));
        return;
    }
    std::string hex;
    CAmount send_amount = 0;
    if (!FluxBuildSweep(km, utxos, m_dest->text().toStdString(), m_fee->value(), hex, send_amount, err)) {
        m_status->setText(QString::fromStdString(err));
        return;
    }
    m_hex->setPlainText(QString::fromStdString(hex));
    m_status->setText(tr("Built locally from %1 UTXO(s), sending %2 sat. Review, then broadcast.")
                          .arg(int(utxos.size()))
                          .arg(qint64(send_amount)));
}

void FluxSweepPage::broadcast()
{
    UniValue params(UniValue::VARR);
    params.push_back(HexInput(m_hex).toStdString());
    UniValue result;
    if (!RpcOrStatus(m_client, "sendrawtransaction", params, result, m_status)) return;
    m_status->setText(result.isStr() ? QString::fromStdString(result.get_str()) : QString::fromStdString(result.write(2)));
}
