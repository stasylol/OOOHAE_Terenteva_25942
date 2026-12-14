#pragma once

#include "model.hpp"
#include "storage.hpp"
#include "discount.hpp"

#include <QMainWindow>
#include <QStackedWidget>
#include <QLineEdit>
#include <QGraphicsItem>
#include <QGraphicsSimpleTextItem>
#include <QGraphicsTextItem>
#include <QGraphicsPixmapItem>
#include <QList>
#include <memory>

namespace cafe {

class MainWindow : public QMainWindow {
    Q_OBJECT
public:
    explicit MainWindow(QWidget* parent = nullptr);

private slots:
    void showMenuScreen();
    void showPromoScreen();
    void showReceiptScreen();
    void addItemById(int itemId);
    void clearOrder();
    void applyPromo();
    void printReceipt();
    void startNewOrder();

private:
    QWidget* buildMenuScreen();
    QWidget* buildPromoScreen();
    QWidget* buildReceiptScreen();

    void refreshMenu();
    void refreshOrderViews();
    void rebuildReceiptText();
    bool tryApplyPromo();
    void setStatusMessage(const QString& text, bool error = false);
    QString moneyLabel(const QString& prefix, Money value) const;
    void removeLineByItemId(int itemId);
    Order& currentOrder();
    const Order& currentOrder() const;

    Catalog catalog_;
    OrderStore store_{"orders.db"};
    std::vector<Order> orders_;
    std::unique_ptr<DiscountPolicy> discountPolicy_ = std::make_unique<NoDiscount>();
    QString promoCode_;
    int currentOrderIndex_ = -1;

    QStackedWidget* pages_ = nullptr;

    // Экран 1 (макет Figma, координаты сцены 3799×2358)
    QLineEdit* searchEdit_ = nullptr;
    QGraphicsSimpleTextItem* searchPlaceholder_ = nullptr;
    QList<QGraphicsItem*> menuRows_;
    QList<QGraphicsSimpleTextItem*> orderLineItems_;
    QGraphicsSimpleTextItem* orderEmptyHint_ = nullptr;
    QGraphicsSimpleTextItem* totalLabel_ = nullptr;
    QGraphicsTextItem* statusLabel_ = nullptr;
    QGraphicsSimpleTextItem* receiptLine2_ = nullptr;

    // Экран 2 (промокод)
    QLineEdit* promoEdit_ = nullptr;
    QGraphicsTextItem* promoStatusLabel_ = nullptr;
    QGraphicsSimpleTextItem* promoSubtotalLabel_ = nullptr;
    QGraphicsSimpleTextItem* promoDiscountLabel_ = nullptr;
    QGraphicsSimpleTextItem* promoPayLabel_ = nullptr;
    QList<QGraphicsSimpleTextItem*> promoOrderLineItems_;
    QGraphicsSimpleTextItem* promoEmptyHint_ = nullptr;
    QGraphicsSimpleTextItem* promoTotalLabel_ = nullptr;
    QGraphicsSimpleTextItem* promoReceiptLine2_ = nullptr;

    // Экран 3 (чек)
    QGraphicsPixmapItem* receiptPhoto_ = nullptr;
    QGraphicsSimpleTextItem* receiptHeader2_ = nullptr;
    QList<QGraphicsSimpleTextItem*> receiptOrderLineItems_;
    QGraphicsSimpleTextItem* receiptEmptyHint_ = nullptr;
    QGraphicsSimpleTextItem* receiptSummaryLabel_ = nullptr;
    QGraphicsSimpleTextItem* receiptTotalLabel_ = nullptr;
    QGraphicsTextItem* receiptStatusLabel_ = nullptr;
};

} // namespace cafe
