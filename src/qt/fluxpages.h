// Copyright (c) 2025-2026 The Bitcoin Flux developers
// Distributed under the MIT software license, see the accompanying
// file COPYING or http://www.opensource.org/licenses/mit-license.php.

#ifndef BITCOIN_QT_FLUXPAGES_H
#define BITCOIN_QT_FLUXPAGES_H

#include <QWidget>

class ClientModel;
class QShowEvent;
class QComboBox;
class QCheckBox;
class QLabel;
class QLineEdit;
class QPlainTextEdit;
class QSpinBox;
class QTableWidget;
class QRImageWidget;

class FluxDashboardPage : public QWidget
{
    Q_OBJECT
public:
    explicit FluxDashboardPage(QWidget* parent = nullptr);
    void setClientModel(ClientModel* model);
private Q_SLOTS:
    void refresh();
protected:
    void showEvent(QShowEvent* event) override;
private:
    ClientModel* m_client{nullptr};
    QLabel* m_height{nullptr};
    QLabel* m_peers{nullptr};
    QLabel* m_mempool{nullptr};
    QLabel* m_fee{nullptr};
    QLabel* m_ibd{nullptr};
    QLabel* m_diff{nullptr};
    QLabel* m_hash{nullptr};
};

class FluxAnalyticsPage : public QWidget
{
    Q_OBJECT
public:
    explicit FluxAnalyticsPage(QWidget* parent = nullptr);
    void setClientModel(ClientModel* model);
private Q_SLOTS:
    void refresh();
protected:
    void showEvent(QShowEvent* event) override;
private:
    ClientModel* m_client{nullptr};
    QWidget* m_chart{nullptr};
};

class FluxPolicyPage : public QWidget
{
    Q_OBJECT
public:
    explicit FluxPolicyPage(QWidget* parent = nullptr);
    void setClientModel(ClientModel* model);
private Q_SLOTS:
    void loadFromNode();
    void applyPreset(int index);
    void applyPolicy();
protected:
    void showEvent(QShowEvent* event) override;
private:
    ClientModel* m_client{nullptr};
    QComboBox* m_preset{nullptr};
    QCheckBox* m_reject_parasites{nullptr};
    QCheckBox* m_reject_tokens{nullptr};
    QCheckBox* m_datacarrier{nullptr};
    QSpinBox* m_datacarriersize{nullptr};
    QCheckBox* m_datacarrierfullcount{nullptr};
    QCheckBox* m_acceptnonstd{nullptr};
    QCheckBox* m_permitbaremultisig{nullptr};
    QCheckBox* m_permitbarepubkey{nullptr};
    QCheckBox* m_subdust{nullptr};
    QComboBox* m_spkreuse{nullptr};
    QCheckBox* m_fullrbf{nullptr};
    QLabel* m_status{nullptr};
};

class FluxMempoolPage : public QWidget
{
    Q_OBJECT
public:
    explicit FluxMempoolPage(QWidget* parent = nullptr);
    void setClientModel(ClientModel* model);
private Q_SLOTS:
    void refresh();
protected:
    void showEvent(QShowEvent* event) override;
private:
    ClientModel* m_client{nullptr};
    QComboBox* m_filter{nullptr};
    QTableWidget* m_table{nullptr};
    QLabel* m_summary{nullptr};
};

class FluxDecodePage : public QWidget
{
    Q_OBJECT
public:
    explicit FluxDecodePage(QWidget* parent = nullptr);
    void setClientModel(ClientModel* model);
private Q_SLOTS:
    void decodeTx();
    void decodeScript();
private:
    ClientModel* m_client{nullptr};
    QPlainTextEdit* m_hex{nullptr};
    QPlainTextEdit* m_out{nullptr};
};

class FluxPublishPage : public QWidget
{
    Q_OBJECT
public:
    explicit FluxPublishPage(QWidget* parent = nullptr);
    void setClientModel(ClientModel* model);
private Q_SLOTS:
    void testAccept();
    void broadcast();
private:
    ClientModel* m_client{nullptr};
    QPlainTextEdit* m_hex{nullptr};
    QPlainTextEdit* m_out{nullptr};
};

class FluxPaperWalletPage : public QWidget
{
    Q_OBJECT
public:
    explicit FluxPaperWalletPage(QWidget* parent = nullptr);
    void setClientModel(ClientModel* model);
private Q_SLOTS:
    void generateKey();
    void recoverKey();
    void encryptKey();
private:
    ClientModel* m_client{nullptr};
    QLineEdit* m_wif{nullptr};
    QLineEdit* m_addr{nullptr};
    QLineEdit* m_addr_pkh{nullptr};
    QLineEdit* m_password{nullptr};
    QLineEdit* m_bip38{nullptr};
    QPlainTextEdit* m_secret_in{nullptr};
    QRImageWidget* m_qr{nullptr};
    QLabel* m_status{nullptr};
};

class FluxEmbedPage : public QWidget
{
    Q_OBJECT
public:
    explicit FluxEmbedPage(QWidget* parent = nullptr);
    void setClientModel(ClientModel* model);
private Q_SLOTS:
    void scanAndBuild();
    void broadcast();
private:
    ClientModel* m_client{nullptr};
    QPlainTextEdit* m_secret{nullptr};
    QLineEdit* m_password{nullptr};
    QLineEdit* m_change{nullptr};
    QPlainTextEdit* m_data{nullptr};
    QSpinBox* m_fee{nullptr};
    QPlainTextEdit* m_hex{nullptr};
    QLabel* m_status{nullptr};
};

class FluxSweepPage : public QWidget
{
    Q_OBJECT
public:
    explicit FluxSweepPage(QWidget* parent = nullptr);
    void setClientModel(ClientModel* model);
private Q_SLOTS:
    void scanAndBuild();
    void broadcast();
private:
    ClientModel* m_client{nullptr};
    QPlainTextEdit* m_secret{nullptr};
    QLineEdit* m_password{nullptr};
    QLineEdit* m_dest{nullptr};
    QSpinBox* m_fee{nullptr};
    QPlainTextEdit* m_hex{nullptr};
    QLabel* m_status{nullptr};
};

#endif // BITCOIN_QT_FLUXPAGES_H
