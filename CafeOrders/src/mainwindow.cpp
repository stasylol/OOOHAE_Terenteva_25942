#include "mainwindow.hpp"

#include <QApplication>
#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QGridLayout>
#include <QFrame>
#include <QPushButton>
#include <QScrollArea>
#include <QMessageBox>
#include <QFileDialog>
#include <QPainter>
#include <QPrinter>
#include <QPrintDialog>
#include <QPixmap>
#include <QFontDatabase>
#include <QDir>
#include <QCoreApplication>
#include <QStyle>
#include <QSizePolicy>
#include <QSpacerItem>
#include <QIntValidator>
#include <QGraphicsDropShadowEffect>
#include <QGraphicsView>
#include <QGraphicsScene>
#include <QGraphicsProxyWidget>
#include <QGraphicsPixmapItem>
#include <QGraphicsSimpleTextItem>
#include <QGraphicsPathItem>
#include <QPainterPath>
#include <QResizeEvent>
#include <QMenu>
#include <QFile>
#include <QGraphicsSceneMouseEvent>
#include <QGraphicsSceneHoverEvent>
#include <QStyleOptionGraphicsItem>
#include <QFontMetricsF>

#include <algorithm>
#include <functional>

namespace cafe {
namespace {

QString rub(Money amount) {
    return QString::fromStdString(formatMoney(amount));
}

QString assetPath(const QString& name) {
    const QString base = QCoreApplication::applicationDirPath();
    const QStringList candidates = {
        base + "/assets/" + name,
        base + "/../assets/" + name,
        base + "/../../assets/" + name,
        QDir::currentPath() + "/assets/" + name,
        QDir::currentPath() + "/CafeOrders/assets/" + name
    };
    for (const auto& p : candidates) {
        if (QFile::exists(p)) return p;
    }
    return candidates.first();
}

QFont designFont(int pixelSize, bool bold = false) {
    QFont font("JetBrains Mono");
    font.setPixelSize(pixelSize);
    font.setWeight(bold ? QFont::Bold : QFont::Normal);
    font.setStyleHint(QFont::Monospace);
    return font;
}

qreal centeredTextX(const QString& text, qreal width, int pixelSize) {
    return (width - QFontMetricsF(designFont(pixelSize)).horizontalAdvance(text)) / 2.0;
}

qreal centeredBaseline(qreal height, int pixelSize) {
    const QFontMetricsF metrics(designFont(pixelSize));
    return (height - metrics.height()) / 2.0 + metrics.ascent();
}

class FitView final : public QGraphicsView {
public:
    explicit FitView(QWidget* parent = nullptr) : QGraphicsView(parent) {}

protected:
    void resizeEvent(QResizeEvent* event) override {
        QGraphicsView::resizeEvent(event);
        if (scene()) {
            // fitInView() оставляет служебный отступ в 2 px и из-за этого
            // масштабирует сетку 3799×2358 не ровно в 1:1. Считаем масштаб
            // сами: при окне design-size картинка совпадает с макетом пиксель
            // в пиксель, а при другом размере просто вписывается с полями.
            const QRectF rect = scene()->sceneRect();
            if (rect.width() > 0 && rect.height() > 0) {
                const qreal scale = std::min(viewport()->width() / rect.width(),
                                             viewport()->height() / rect.height());
                setTransform(QTransform::fromScale(scale, scale));
            }
            if (!qEnvironmentVariableIsEmpty("CAFE_DEBUG_VIEW")) {
                qDebug() << "viewport" << viewport()->size() << "transform" << transform()
                         << "sceneRect" << scene()->sceneRect();
            }
        }
    }
};

// Строка меню: название крупным шрифтом и цена чуть мельче, как в макете.
class MenuRowItem final : public QGraphicsItem {
public:
    MenuRowItem(int itemId, QString name, QString price, std::function<void(int)> onPick)
        : itemId_(itemId), name_(std::move(name)), price_(std::move(price)), onPick_(std::move(onPick)) {
        setAcceptHoverEvents(true);
        setAcceptedMouseButtons(Qt::LeftButton);
        setCursor(Qt::PointingHandCursor);
    }

    int itemId() const { return itemId_; }

    QRectF boundingRect() const override { return QRectF(0, -14, 1840, 160); }

    void paint(QPainter* painter, const QStyleOptionGraphicsItem*, QWidget*) override {
        if (hovered_) {
            painter->setPen(Qt::NoPen);
            painter->setBrush(QColor(255, 255, 255, 90));
            painter->drawRoundedRect(QRectF(-18, -10, 1876, 150), 20, 20);
        }
        const QFont nameFont = designFont(96);
        const QFont priceFont = designFont(46);
        const QFontMetricsF nameMetrics(nameFont);
        painter->setPen(QColor("#000000"));
        painter->setFont(nameFont);
        painter->drawText(QPointF(0, nameMetrics.ascent()), name_);
        painter->setFont(priceFont);
        painter->drawText(QPointF(nameMetrics.horizontalAdvance(name_) + 34, nameMetrics.ascent()), price_);
    }

protected:
    void hoverEnterEvent(QGraphicsSceneHoverEvent*) override { hovered_ = true; update(); }
    void hoverLeaveEvent(QGraphicsSceneHoverEvent*) override { hovered_ = false; update(); }
    void mousePressEvent(QGraphicsSceneMouseEvent* event) override {
        if (event->button() == Qt::LeftButton) {
            event->accept();
            onPick_(itemId_);
        } else {
            QGraphicsItem::mousePressEvent(event);
        }
    }

private:
    int itemId_;
    QString name_;
    QString price_;
    std::function<void(int)> onPick_;
    bool hovered_ = false;
};

// Скруглённая плашка макета: поиск и кнопка «дальше».
class PillItem final : public QGraphicsItem {
public:
    PillItem(QSizeF size, qreal radius, std::function<void()> onClick,
             QString label = {}, qreal labelX = 0, int fontPx = 96)
        : size_(size), radius_(radius), onClick_(std::move(onClick)),
          label_(std::move(label)), labelX_(labelX), fontPx_(fontPx) {
        setAcceptHoverEvents(true);
        setAcceptedMouseButtons(Qt::LeftButton);
        setCursor(Qt::PointingHandCursor);
    }

    QRectF boundingRect() const override { return QRectF(0, 0, size_.width(), size_.height()); }

    void setColors(const QColor& normal, const QColor& hover, const QColor& pressed) {
        normalColor_ = normal;
        hoverColor_ = hover;
        pressedColor_ = pressed;
        update();
    }

    void setLabelBaseline(qreal baseline) {
        labelBaseline_ = baseline;
        update();
    }

    void paint(QPainter* painter, const QStyleOptionGraphicsItem*, QWidget*) override {
        painter->setRenderHint(QPainter::Antialiasing, true);
        painter->setPen(QPen(QColor("#000000"), 1));
        painter->setBrush(pressed_ ? pressedColor_ : hovered_ ? hoverColor_ : normalColor_);
        painter->drawRoundedRect(QRectF(0, 0, size_.width(), size_.height()), radius_, radius_);
        if (!label_.isEmpty()) {
            const QFont font = designFont(fontPx_);
            const QFontMetricsF metrics(font);
            painter->setFont(font);
            painter->setPen(QColor("#000000"));
            painter->drawText(QPointF(labelX_, labelBaseline_ >= 0 ? labelBaseline_ : metrics.ascent()), label_);
        }
    }

protected:
    void hoverEnterEvent(QGraphicsSceneHoverEvent*) override { hovered_ = true; update(); }
    void hoverLeaveEvent(QGraphicsSceneHoverEvent*) override { hovered_ = false; pressed_ = false; update(); }
    void mousePressEvent(QGraphicsSceneMouseEvent* event) override {
        if (event->button() == Qt::LeftButton) {
            pressed_ = true;
            update();
            event->accept();
        } else {
            QGraphicsItem::mousePressEvent(event);
        }
    }
    void mouseReleaseEvent(QGraphicsSceneMouseEvent* event) override {
        if (event->button() == Qt::LeftButton && pressed_) {
            pressed_ = false;
            update();
            if (boundingRect().contains(event->pos())) onClick_();
            event->accept();
        } else {
            QGraphicsItem::mouseReleaseEvent(event);
        }
    }

private:
    QSizeF size_;
    qreal radius_;
    std::function<void()> onClick_;
    QString label_;
    qreal labelX_;
    int fontPx_;
    qreal labelBaseline_ = -1;
    bool hovered_ = false;
    bool pressed_ = false;
    QColor normalColor_ = QColor("#e89db9");
    QColor hoverColor_ = QColor("#e188a8");
    QColor pressedColor_ = QColor("#d97b9c");
};

// Текстовая ссылка макета: «назад», «к меню» и т.п.
class ClickTextItem final : public QGraphicsSimpleTextItem {
public:
    ClickTextItem(QString text, std::function<void()> onClick)
        : QGraphicsSimpleTextItem(std::move(text)), onClick_(std::move(onClick)) {
        setAcceptHoverEvents(true);
        setAcceptedMouseButtons(Qt::LeftButton);
        setCursor(Qt::PointingHandCursor);
    }

    void setBaseColor(const QColor& color) { baseColor_ = color; setBrush(color); }

protected:
    void hoverEnterEvent(QGraphicsSceneHoverEvent*) override { setBrush(QColor("#7A2E4E")); }
    void hoverLeaveEvent(QGraphicsSceneHoverEvent*) override { setBrush(baseColor_); }
    void mousePressEvent(QGraphicsSceneMouseEvent* event) override {
        if (event->button() == Qt::LeftButton) {
            event->accept();
            onClick_();
        } else {
            QGraphicsSimpleTextItem::mousePressEvent(event);
        }
    }

private:
    std::function<void()> onClick_;
    QColor baseColor_ = QColor("#000000");
};

} // namespace

MainWindow::MainWindow(QWidget* parent) : QMainWindow(parent) {
    setWindowTitle("Учёт заказов в кафе");
    resize(1320, 840);
    setMinimumSize(1120, 720);
    setStyleSheet("QMainWindow { background:#F8BAD1; } QWidget { font-family: 'Arial'; color:#5A2140; }"
                  "QLineEdit { background: rgba(255,255,255,0.78); border:2px solid #F09BC0; border-radius:16px;"
                  " padding:10px 14px; font-size:16px; }"
                  "QListWidget { background: rgba(255,255,255,0.72); border:none; border-radius:16px; padding:8px; font-size:15px; }"
                  "QLabel { font-size:16px; }");

    QFontDatabase::addApplicationFont(assetPath("fonts/JetBrainsMono-Regular.ttf"));
    QFontDatabase::addApplicationFont(assetPath("fonts/JetBrainsMono-Bold.ttf"));

    try {
        orders_ = store_.load(catalog_);
    } catch (const std::exception& e) {
        QMessageBox::warning(this, "Файл заказов", QString("Не удалось загрузить orders.db: %1\nБудет создан новый список.").arg(e.what()));
        orders_.clear();
    }

    pages_ = new QStackedWidget(this);
    setCentralWidget(pages_);
    pages_->addWidget(buildMenuScreen());
    pages_->addWidget(buildPromoScreen());
    pages_->addWidget(buildReceiptScreen());

    if (orders_.empty()) {
        orders_.emplace_back(1);
        currentOrderIndex_ = 0;
        store_.save(orders_);
    } else {
        // Берём последний "Новый" заказ, иначе создаём новый.
        currentOrderIndex_ = -1;
        for (int i = static_cast<int>(orders_.size()) - 1; i >= 0; --i) {
            if (orders_[static_cast<std::size_t>(i)].status() == Status::New) {
                currentOrderIndex_ = i;
                break;
            }
        }
        if (currentOrderIndex_ < 0) {
            orders_.emplace_back(static_cast<int>(orders_.size()) + 1);
            currentOrderIndex_ = static_cast<int>(orders_.size()) - 1;
            store_.save(orders_);
        }
    }
    refreshMenu();
    refreshOrderViews();
    showMenuScreen();
}

QWidget* MainWindow::buildMenuScreen() {
    auto* view = new FitView(this);
    view->setRenderHints(QPainter::Antialiasing | QPainter::TextAntialiasing | QPainter::SmoothPixmapTransform);
    view->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    view->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    view->setFrameShape(QFrame::NoFrame);
    view->setBackgroundBrush(QColor("#F8BAD1"));

    auto* scene = new QGraphicsScene(view);
    scene->setSceneRect(0, 0, 3799, 2358);
    view->setScene(scene);

    // Фон макета (Group 2 из Figma).
    auto* background = scene->addRect(0, 0, 3799, 2358, Qt::NoPen, QColor("#F8BAD1"));
    background->setZValue(-100);

    // Фотография правой панели. В макете она выходит за верхнюю границу кадра,
    // поэтому сдвигаем её вверх и даём сцене обрезать лишнее.
    QPixmap rightPanel(assetPath("figma1/rectangle_1.png"));
    if (!rightPanel.isNull()) {
        auto* item = scene->addPixmap(rightPanel);
        item->setPos(2185, -148);
        item->setZValue(-10);
    }

    // Заголовок.
    auto* title = scene->addSimpleText(" МЕНЮ", designFont(128));
    title->setBrush(Qt::black);
    title->setPos(130, 95);
    title->setZValue(1);

    // Поле поиска: плашка и прозрачный QLineEdit поверх неё.
    auto* searchPill = new PillItem(QSizeF(1542.09, 306.63), 56, [this]() {
        if (searchEdit_) searchEdit_->setFocus(Qt::MouseFocusReason);
    });
    searchPill->setPos(153.67, 346.27);
    searchPill->setZValue(0);
    scene->addItem(searchPill);

    searchPlaceholder_ = scene->addSimpleText("поиск", designFont(64));
    searchPlaceholder_->setBrush(Qt::black);
    searchPlaceholder_->setPos(248, 424.27);
    searchPlaceholder_->setZValue(1);

    searchEdit_ = new QLineEdit;
    searchEdit_->setObjectName("searchEdit");
    searchEdit_->setFont(designFont(64));
    searchEdit_->setStyleSheet(
        "QLineEdit { background:transparent; border:none; color:#000000; padding:0;"
        " selection-background-color:#d97b9c; selection-color:#000000; }");
    connect(searchEdit_, &QLineEdit::textChanged, this, &MainWindow::refreshMenu);
    auto* searchProxy = scene->addWidget(searchEdit_);
    searchProxy->setGeometry(QRectF(248, 424, 1380, 85));
    searchProxy->setZValue(2);

    // Подпись раздела.
    auto* category = scene->addSimpleText("горячее", designFont(64));
    category->setBrush(Qt::black);
    category->setPos(154, 702);
    category->setZValue(1);

    // Строки меню.
    for (const auto& item : catalog_.items()) {
        const QString name = QString::fromStdString(item->name());
        const QString price = rub(item->price());
        auto* row = new MenuRowItem(item->id(), name, price, [this](int id) { addItemById(id); });
        row->setData(0, name.toLower());
        row->setPos(248, 848);
        row->setZValue(1);
        scene->addItem(row);
        menuRows_.append(row);
    }

    // Правая панель: шапка чека из макета.
    auto* receiptLine1 = scene->addSimpleText("ООО “ХАЕ” кофейня", designFont(64));
    receiptLine1->setBrush(Qt::black);
    receiptLine1->setPos(2553, 289);
    receiptLine1->setZValue(2);

    receiptLine2_ = scene->addSimpleText("ЧЕК: №0001", designFont(64));
    receiptLine2_->setBrush(Qt::black);
    receiptLine2_->setPos(2553, 389);
    receiptLine2_->setZValue(2);

    auto* receiptLine3 = scene->addSimpleText("г. Новосибирск", designFont(64));
    receiptLine3->setBrush(Qt::black);
    receiptLine3->setPos(2553, 489);
    receiptLine3->setZValue(2);

    auto* orderTitle = scene->addSimpleText("заказ", designFont(64));
    orderTitle->setBrush(Qt::black);
    orderTitle->setPos(2431, 848);
    orderTitle->setZValue(2);

    orderEmptyHint_ = scene->addSimpleText("пока пусто — выберите блюдо", designFont(40));
    orderEmptyHint_->setBrush(QColor("#7A4661"));
    orderEmptyHint_->setPos(2431, 960);
    orderEmptyHint_->setZValue(2);

    // Строки текущего заказа (до 6 различных позиций).
    for (int i = 0; i < 6; ++i) {
        auto* line = scene->addSimpleText(QString(), designFont(48));
        line->setBrush(Qt::black);
        line->setPos(2431, 960 + i * 72);
        line->setZValue(2);
        line->setVisible(false);
        orderLineItems_.append(line);
    }

    // Итог.
    totalLabel_ = scene->addSimpleText(QString(), designFont(64));
    totalLabel_->setBrush(Qt::black);
    totalLabel_->setPos(2431, 1435);
    totalLabel_->setZValue(2);

    // Подсказки/ошибки — маленькой строкой под итогом.
    statusLabel_ = new QGraphicsTextItem;
    statusLabel_->setFont(designFont(36));
    statusLabel_->setDefaultTextColor(QColor("#5A2140"));
    statusLabel_->setTextWidth(1050);
    statusLabel_->document()->setDocumentMargin(0);
    statusLabel_->setPos(2431, 1530);
    statusLabel_->setZValue(2);
    scene->addItem(statusLabel_);

    // Кнопка «дальше».
    auto* next = new PillItem(QSizeF(993, 192), 32, [this]() { showPromoScreen(); },
                             "дальше", 311, 96);
    next->setPos(606, 1933);
    next->setZValue(1);
    scene->addItem(next);

    // Декоративная картинка в правом нижнем углу.
    QPixmap decoPix(assetPath("figma1/rectangle_5.png"));
    if (!decoPix.isNull()) {
        auto* deco = scene->addPixmap(decoPix);
        deco->setPos(3182, 1786);
        deco->setZValue(0);
    }

    // Контекстное меню по строкам заказа: удалить позицию или очистить заказ.
    view->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(view, &QWidget::customContextMenuRequested, this, [this, view](const QPoint& position) {
        const QPointF point = view->mapToScene(position);
        if (point.x() < 2400 || point.y() < 930 || point.y() > 1430) return;
        QMenu menu(this);
        const auto lines = currentOrder().lines();
        for (const auto& line : lines) {
            const auto& item = catalog_.item(line.itemId);
            menu.addAction(QString("Убрать «%1»").arg(QString::fromStdString(item.name())))
                ->setData(line.itemId);
        }
        if (lines.empty()) {
            menu.addAction("Заказ пока пуст")->setEnabled(false);
        } else {
            menu.addSeparator();
            menu.addAction("Очистить заказ")->setData(0);
        }
        QAction* chosen = menu.exec(view->mapToGlobal(position));
        if (!chosen) return;
        const int id = chosen->data().toInt();
        if (id > 0) {
            removeLineByItemId(id);
        } else {
            clearOrder();
        }
    });

    refreshMenu();
    return view;
}

QWidget* MainWindow::buildPromoScreen() {
    // Экран 2 из архива Untitled-4/Untitled-5 (Group_6). В QML группа начинается на 177 px
    // ниже кадра, поэтому координаты макета сдвинуты вверх на 177 px.
    auto* view = new FitView(this);
    view->setRenderHints(QPainter::Antialiasing | QPainter::TextAntialiasing | QPainter::SmoothPixmapTransform);
    view->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    view->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    view->setFrameShape(QFrame::NoFrame);
    view->setBackgroundBrush(QColor("#F8BAD1"));

    auto* scene = new QGraphicsScene(view);
    scene->setSceneRect(0, 0, 3799, 2358);
    view->setScene(scene);

    auto* background = scene->addRect(0, 0, 3799, 2358, Qt::NoPen, QColor("#F8BAD1"));
    background->setZValue(-100);

    // Фотография чека из макета (rectangle_7.png, он же rectangle_1.png).
    QPixmap rightPanel(assetPath("figma1/rectangle_1.png"));
    if (!rightPanel.isNull()) {
        auto* item = scene->addPixmap(rightPanel);
        item->setPos(2211, -177);
        item->setZValue(-10);
    }

    // Ссылка назад: в макете её нет, но без неё с экрана не вернуться.
    auto* back = new ClickTextItem("назад в меню", [this]() { showMenuScreen(); });
    back->setFont(designFont(48));
    back->setPos(154, 40);
    back->setZValue(2);
    scene->addItem(back);

    // Заголовок «Промокод» из Group_6.
    auto* title = scene->addSimpleText("Промокод", designFont(96, true));
    title->setBrush(Qt::black);
    title->setPos(446, 618);
    title->setZValue(1);

    // Большое поле ввода: скруглённая плашка 1501×555 из макета.
    auto* fieldPill = new PillItem(QSizeF(1501, 555), 92.5, [this]() {
        if (promoEdit_) promoEdit_->setFocus(Qt::MouseFocusReason);
    });
    fieldPill->setPos(398, 959);
    fieldPill->setZValue(0);
    scene->addItem(fieldPill);

    promoEdit_ = new QLineEdit;
    promoEdit_->setObjectName("promoEdit");
    promoEdit_->setFont(designFont(96));
    promoEdit_->setPlaceholderText("введите промокод");
    promoEdit_->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    QPalette palette = promoEdit_->palette();
    palette.setColor(QPalette::PlaceholderText, QColor("#4A2233"));
    palette.setColor(QPalette::Text, QColor("#000000"));
    promoEdit_->setPalette(palette);
    promoEdit_->setStyleSheet(
        "QLineEdit { background:transparent; border:none; padding:0 40px;"
        " selection-background-color:#d97b9c; selection-color:#000000; }");
    connect(promoEdit_, &QLineEdit::returnPressed, this, &MainWindow::applyPromo);
    auto* promoProxy = scene->addWidget(promoEdit_);
    promoProxy->setGeometry(QRectF(438, 1156, 1421, 160));
    promoProxy->setZValue(2);

    // Статус применения и пересчёт суммы под полем.
    promoStatusLabel_ = new QGraphicsTextItem;
    promoStatusLabel_->setFont(designFont(44));
    promoStatusLabel_->setDefaultTextColor(QColor("#5A2140"));
    promoStatusLabel_->setTextWidth(1450);
    promoStatusLabel_->document()->setDocumentMargin(0);
    promoStatusLabel_->setPos(446, 1550);
    promoStatusLabel_->setZValue(2);
    scene->addItem(promoStatusLabel_);

    promoSubtotalLabel_ = scene->addSimpleText(QString(), designFont(48));
    promoSubtotalLabel_->setBrush(Qt::black);
    promoSubtotalLabel_->setPos(446, 1640);
    promoSubtotalLabel_->setZValue(1);

    promoDiscountLabel_ = scene->addSimpleText(QString(), designFont(48));
    promoDiscountLabel_->setBrush(Qt::black);
    promoDiscountLabel_->setPos(446, 1700);
    promoDiscountLabel_->setZValue(1);

    promoPayLabel_ = scene->addSimpleText(QString(), designFont(56, true));
    promoPayLabel_->setBrush(Qt::black);
    promoPayLabel_->setPos(446, 1770);
    promoPayLabel_->setZValue(1);

    // Единственная кнопка шага: применяет промокод и открывает чек.
    auto* next = new PillItem(QSizeF(993, 192), 32, [this]() {
        if (tryApplyPromo()) showReceiptScreen();
    }, "дальше", 292, 96);
    // В макете подпись кнопки опущена на 25 px ниже её верхнего края.
    next->setLabelBaseline(QFontMetricsF(designFont(96)).ascent() + 26);
    next->setPos(856, 1902);
    next->setZValue(1);
    scene->addItem(next);

    // Правая панель из Group_6: шапка чека, состав и итог.
    auto* receiptLine1 = scene->addSimpleText("ООО “ХАЕ” кофейня", designFont(64));
    receiptLine1->setBrush(Qt::black);
    receiptLine1->setPos(2639, 259);
    receiptLine1->setZValue(2);

    promoReceiptLine2_ = scene->addSimpleText("ЧЕК: №0001", designFont(64));
    promoReceiptLine2_->setBrush(Qt::black);
    promoReceiptLine2_->setPos(2639, 359);
    promoReceiptLine2_->setZValue(2);

    auto* receiptLine3 = scene->addSimpleText("г. Новосибирск", designFont(64));
    receiptLine3->setBrush(Qt::black);
    receiptLine3->setPos(2639, 459);
    receiptLine3->setZValue(2);

    auto* orderTitle = scene->addSimpleText("заказ", designFont(64));
    orderTitle->setBrush(Qt::black);
    orderTitle->setPos(2550, 959);
    orderTitle->setZValue(2);

    promoEmptyHint_ = scene->addSimpleText("пока пусто — выберите блюдо", designFont(40));
    promoEmptyHint_->setBrush(QColor("#7A4661"));
    promoEmptyHint_->setPos(2550, 1071);
    promoEmptyHint_->setZValue(2);

    for (int i = 0; i < 6; ++i) {
        auto* line = scene->addSimpleText(QString(), designFont(44));
        line->setBrush(Qt::black);
        line->setPos(2550, 1071 + i * 56);
        line->setZValue(2);
        line->setVisible(false);
        promoOrderLineItems_.append(line);
    }

    promoTotalLabel_ = scene->addSimpleText(QString(), designFont(64));
    promoTotalLabel_->setBrush(Qt::black);
    promoTotalLabel_->setPos(2485, 1429);
    promoTotalLabel_->setZValue(2);

    return view;
}

QWidget* MainWindow::buildReceiptScreen() {
    // Экран 3 из архива Untitled-4/Untitled-5 (Group_7). Кадр сдвинут влево на 25 px,
    // поэтому координаты QML уменьшены на 25 по X.
    auto* view = new FitView(this);
    view->setRenderHints(QPainter::Antialiasing | QPainter::TextAntialiasing | QPainter::SmoothPixmapTransform);
    view->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    view->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    view->setFrameShape(QFrame::NoFrame);
    view->setBackgroundBrush(QColor("#F8BAD1"));

    auto* scene = new QGraphicsScene(view);
    scene->setSceneRect(0, 0, 3799, 2358);
    view->setScene(scene);

    auto* background = scene->addRect(0, 0, 3799, 2358, Qt::NoPen, QColor("#F8BAD1"));
    background->setZValue(-100);

    // Фотография чека из макета (rectangle_12.png, он же rectangle_1.png).
    QPixmap receiptPix(assetPath("figma1/rectangle_1.png"));
    receiptPhoto_ = scene->addPixmap(receiptPix);
    receiptPhoto_->setPos(1144, 24);
    receiptPhoto_->setZValue(-10);

    // Шапка чека: координаты текста из Group_7.
    auto* header1 = scene->addSimpleText("ООО “ХАЕ” кофейня", designFont(64));
    header1->setBrush(Qt::black);
    header1->setPos(1548, 459);
    header1->setZValue(2);

    receiptHeader2_ = scene->addSimpleText("ЧЕК: №0001", designFont(64));
    receiptHeader2_->setBrush(Qt::black);
    receiptHeader2_->setPos(1548, 559);
    receiptHeader2_->setZValue(2);

    auto* header3 = scene->addSimpleText("г. Новосибирск", designFont(64));
    header3->setBrush(Qt::black);
    header3->setPos(1548, 659);
    header3->setZValue(2);

    auto* orderTitle = scene->addSimpleText("заказ", designFont(64));
    orderTitle->setBrush(Qt::black);
    orderTitle->setPos(1389, 1144);
    orderTitle->setZValue(2);

    receiptEmptyHint_ = scene->addSimpleText("пока пусто — выберите блюдо", designFont(40));
    receiptEmptyHint_->setBrush(QColor("#7A4661"));
    receiptEmptyHint_->setPos(1389, 1216);
    receiptEmptyHint_->setZValue(2);

    // До шести строк заказа: компактнее, чем на первом экране, чтобы
    // все позиции поместились на бумаге до строки «ИТОГО».
    for (int i = 0; i < 6; ++i) {
        auto* line = scene->addSimpleText(QString(), designFont(40));
        line->setBrush(Qt::black);
        line->setPos(1389, 1216 + i * 48);
        line->setZValue(2);
        line->setVisible(false);
        receiptOrderLineItems_.append(line);
    }

    // Одна строка «сумма · скидка» между пунктиром на бумаге (y≈1526)
    // и итогом макета (y=1616): так живые данные не рвут пунктирную линию.
    receiptSummaryLabel_ = scene->addSimpleText(QString(), designFont(40));
    receiptSummaryLabel_->setBrush(Qt::black);
    receiptSummaryLabel_->setPos(1324, 1540);
    receiptSummaryLabel_->setZValue(2);

    receiptTotalLabel_ = scene->addSimpleText(QString(), designFont(64));
    receiptTotalLabel_->setBrush(Qt::black);
    receiptTotalLabel_->setPos(1324, 1616);
    receiptTotalLabel_->setZValue(2);

    // Баннер и декоративные картинки из Group_7.
    auto addDecor = [&](const QString& name, qreal x, qreal y, qreal z) {
        QPixmap pix(assetPath(name));
        if (pix.isNull()) return;
        auto* item = scene->addPixmap(pix);
        item->setPos(x, y);
        item->setZValue(z);
    };
    addDecor("figma3/element.png", 1035, 101, 3);
    addDecor("figma3/rectangle_13.png", 2129, 1969, 4);
    addDecor("figma3/rectangle_14.png", 2821, 732, 5);
    addDecor("figma3/rectangle_15.png", -25, 580, 6);

    // Действия справа: печать, сохранение TXT и новый заказ. Компактная
    // колонка в свободном углу, чтобы не перекрывать композицию макета.
    const QSizeF actionSize(620, 130);
    const qreal actionX = 2960;
    auto* print = new PillItem(actionSize, 28, [this]() { printReceipt(); },
                              "распечатать", centeredTextX("распечатать", actionSize.width(), 52), 52);
    print->setLabelBaseline(centeredBaseline(actionSize.height(), 52));
    print->setPos(actionX, 1820);
    print->setZValue(1);
    scene->addItem(print);

    auto* save = new PillItem(QSizeF(950, 180), 32, [this]() {
        try {
            const auto& order = currentOrder();
            const QString suggested = QDir::currentPath() + QString("/receipt_order_%1.txt").arg(order.id());
            const QString path = QFileDialog::getSaveFileName(this, "Сохранить чек", suggested, "Text (*.txt)");
            if (path.isEmpty()) return;
            QFile f(path);
            if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate | QIODevice::Text)) {
                throw std::runtime_error("Не удалось открыть файл для записи.");
            }
            f.write(makeReceipt(order, catalog_).c_str());
            f.close();
            if (receiptStatusLabel_) {
                receiptStatusLabel_->setDefaultTextColor(QColor("#2E7D57"));
                receiptStatusLabel_->setPlainText("Чек сохранён: " + path);
            }
        } catch (const std::exception& e) {
            if (receiptStatusLabel_) {
                receiptStatusLabel_->setDefaultTextColor(QColor("#C0395A"));
                receiptStatusLabel_->setPlainText(QString("Ошибка: %1").arg(e.what()));
            }
        }
    }, "сохранить TXT", centeredTextX("сохранить TXT", actionSize.width(), 52), 52);
    save->setLabelBaseline(centeredBaseline(actionSize.height(), 52));
    save->setPos(actionX, 1990);
    save->setZValue(1);
    scene->addItem(save);

    auto* fresh = new PillItem(actionSize, 28, [this]() { startNewOrder(); },
                              "новый заказ", centeredTextX("новый заказ", actionSize.width(), 52), 52);
    fresh->setLabelBaseline(centeredBaseline(actionSize.height(), 52));
    fresh->setPos(actionX, 2160);
    fresh->setZValue(1);
    scene->addItem(fresh);

    // В макете этих кнопок нет, поэтому вторичные действия делаем
    // контурными: они читаются, но не спорят с композицией Figma.
    for (PillItem* pill : {print, save, fresh}) {
        pill->setColors(QColor("#F9C8DA"), QColor("#F3A8C5"), QColor("#E89DB9"));
    }

    receiptStatusLabel_ = new QGraphicsTextItem;
    receiptStatusLabel_->setFont(designFont(44));
    receiptStatusLabel_->setDefaultTextColor(QColor("#5A2140"));
    receiptStatusLabel_->setTextWidth(1000);
    receiptStatusLabel_->document()->setDocumentMargin(0);
    receiptStatusLabel_->setPos(2760, 240);
    receiptStatusLabel_->setZValue(2);
    scene->addItem(receiptStatusLabel_);

    auto* back = new ClickTextItem("назад к промокоду", [this]() { showPromoScreen(); });
    back->setFont(designFont(48));
    back->setPos(2760, 140);
    back->setZValue(2);
    scene->addItem(back);

    return view;
}

void MainWindow::showMenuScreen() { pages_->setCurrentIndex(0); refreshOrderViews(); }
void MainWindow::showPromoScreen() {
    if (currentOrder().lines().empty()) {
        setStatusMessage("Добавьте хотя бы одну позицию перед переходом к промокоду.", true);
        return;
    }
    pages_->setCurrentIndex(1);
    refreshOrderViews();
    if (promoStatusLabel_ && promoStatusLabel_->toPlainText().trimmed().isEmpty()) {
        const int percent = currentOrder().discount();
        promoStatusLabel_->setDefaultTextColor(QColor("#5A2140"));
        promoStatusLabel_->setPlainText(percent > 0
            ? QString("Действует скидка: %1%").arg(percent)
            : QString("Введите промокод или нажмите «дальше» без скидки."));
    }
}
void MainWindow::showReceiptScreen() {
    if (currentOrder().lines().empty()) {
        setStatusMessage("Чек пустого заказа недоступен.", true);
        return;
    }
    pages_->setCurrentIndex(2);
    refreshOrderViews();
    rebuildReceiptText();
}

Order& MainWindow::currentOrder() { return orders_.at(static_cast<std::size_t>(currentOrderIndex_)); }
const Order& MainWindow::currentOrder() const { return orders_.at(static_cast<std::size_t>(currentOrderIndex_)); }

QString MainWindow::moneyLabel(const QString& prefix, Money value) const {
    return prefix + rub(value);
}

void MainWindow::setStatusMessage(const QString& text, bool error) {
    if (!statusLabel_) return;
    statusLabel_->setDefaultTextColor(error ? QColor("#C0395A") : QColor("#2E7D57"));
    statusLabel_->setPlainText(text);
}

void MainWindow::refreshMenu() {
    if (menuRows_.isEmpty()) return;
    const QString filter = searchEdit_ ? searchEdit_->text().trimmed().toLower() : QString();
    int visible = 0;
    for (auto* base : menuRows_) {
        auto* row = static_cast<MenuRowItem*>(base);
        const QString hay = row->data(0).toString().toLower();
        const bool matches = filter.isEmpty() || hay.contains(filter);
        row->setVisible(matches);
        if (matches) {
            row->setPos(248, 848 + visible * 169);
            ++visible;
        }
    }
    if (searchPlaceholder_) {
        searchPlaceholder_->setVisible(filter.isEmpty());
    }
}

void MainWindow::addItemById(int itemId) {
    try {
        const auto& menuItem = catalog_.item(itemId);
        auto updated = orders_;
        updated[static_cast<std::size_t>(currentOrderIndex_)].addItem(menuItem, 1);
        store_.save(updated);
        orders_.swap(updated);
        refreshOrderViews();
        setStatusMessage(QString("Добавлено: %1").arg(QString::fromStdString(menuItem.name())));
    } catch (const std::exception& e) {
        setStatusMessage(QString("Ошибка: %1").arg(e.what()), true);
    }
}

void MainWindow::removeLineByItemId(int itemId) {
    if (itemId <= 0) return;
    try {
        auto updated = orders_;
        updated[static_cast<std::size_t>(currentOrderIndex_)].removeItem(itemId);
        store_.save(updated);
        orders_.swap(updated);
        refreshOrderViews();
        setStatusMessage("Позиция удалена.");
    } catch (const std::exception& e) {
        setStatusMessage(QString("Ошибка: %1").arg(e.what()), true);
    }
}

void MainWindow::clearOrder() {
    try {
        auto updated = orders_;
        auto& o = updated[static_cast<std::size_t>(currentOrderIndex_)];
        // Удаляем все строки через существующий публичный API.
        const auto lines = o.lines();
        for (const auto& line : lines) {
            o.removeItem(line.itemId);
        }
        o.setDiscount(0);
        store_.save(updated);
        orders_.swap(updated);
        discountPolicy_ = std::make_unique<NoDiscount>();
        promoCode_.clear();
        if (promoEdit_) promoEdit_->clear();
        if (promoStatusLabel_) promoStatusLabel_->setPlainText("Скидка сброшена.");
        refreshOrderViews();
        setStatusMessage("Заказ очищен.");
    } catch (const std::exception& e) {
        setStatusMessage(QString("Ошибка: %1").arg(e.what()), true);
    }
}

void MainWindow::applyPromo() {
    (void)tryApplyPromo();
}

bool MainWindow::tryApplyPromo() {
    try {
        const QString code = promoEdit_ ? promoEdit_->text().trimmed() : QString();
        PromoCatalog promoCatalog;
        // Полиморфизм: работаем через базовый интерфейс DiscountPolicy.
        discountPolicy_ = promoCatalog.fromCode(code.toStdString());

        auto updated = orders_;
        updated[static_cast<std::size_t>(currentOrderIndex_)].setDiscount(discountPolicy_->percent());
        store_.save(updated);
        orders_.swap(updated);
        promoCode_ = code.trimmed().toUpper();

        if (promoStatusLabel_) {
            promoStatusLabel_->setDefaultTextColor(QColor("#2E7D57"));
            if (discountPolicy_->percent() > 0) {
                promoStatusLabel_->setPlainText(QString("Применено: %1")
                    .arg(QString::fromStdString(discountPolicy_->name())));
            } else {
                promoStatusLabel_->setPlainText("Промокод не указан — скидка не применена.");
            }
        }
        refreshOrderViews();
        return true;
    } catch (const std::exception& e) {
        if (promoStatusLabel_) {
            promoStatusLabel_->setDefaultTextColor(QColor("#C0395A"));
            promoStatusLabel_->setPlainText(QString("Ошибка: %1").arg(e.what()));
        }
        return false;
    }
}

void MainWindow::refreshOrderViews() {
    if (currentOrderIndex_ < 0 || orders_.empty()) return;
    const auto& order = currentOrder();
    const auto lines = order.lines();

    auto fillPool = [&](const QList<QGraphicsSimpleTextItem*>& pool) {
        for (int i = 0; i < pool.size(); ++i) {
            auto* item = pool.at(i);
            const bool used = i < static_cast<int>(lines.size());
            item->setVisible(used);
            if (!used) continue;
            const auto& line = lines[static_cast<std::size_t>(i)];
            const auto& menuItem = catalog_.item(line.itemId);
            item->setText(QString("%1 × %2 = %3")
                .arg(QString::fromStdString(menuItem.name()))
                .arg(line.quantity)
                .arg(rub(line.unitPrice * line.quantity)));
        }
    };
    fillPool(orderLineItems_);
    fillPool(promoOrderLineItems_);
    fillPool(receiptOrderLineItems_);
    // В правой панели второго экрана между заголовком «заказ» и пунктиром
    // помещается около четырёх строк. Если позиций больше, уплотняем их.
    {
        const int count = static_cast<int>(promoOrderLineItems_.size());
        const bool dense = lines.size() > 4;
        const int fontPx = dense ? 36 : 44;
        const qreal step = dense ? 40 : 56;
        for (int i = 0; i < count; ++i) {
            promoOrderLineItems_[i]->setFont(designFont(fontPx));
            promoOrderLineItems_[i]->setPos(2550, 1071 + i * step);
        }
    }
    if (orderEmptyHint_) orderEmptyHint_->setVisible(lines.empty());
    if (promoEmptyHint_) promoEmptyHint_->setVisible(lines.empty());
    if (receiptEmptyHint_) receiptEmptyHint_->setVisible(lines.empty());

    const auto t = order.totals();
    if (totalLabel_) totalLabel_->setText(moneyLabel("ИТОГО = ", t.payable));
    if (promoTotalLabel_) promoTotalLabel_->setText(moneyLabel("ИТОГО = ", t.payable));
    if (receiptTotalLabel_) receiptTotalLabel_->setText(moneyLabel("ИТОГО = ", t.payable));

    const QString number = QString("ЧЕК: №%1").arg(order.id(), 4, 10, QChar('0'));
    if (receiptLine2_) receiptLine2_->setText(number);
    if (promoReceiptLine2_) promoReceiptLine2_->setText(number);
    if (receiptHeader2_) receiptHeader2_->setText(number);

    if (promoSubtotalLabel_) promoSubtotalLabel_->setText(moneyLabel("сумма без скидки: ", t.subtotal));
    if (promoDiscountLabel_) promoDiscountLabel_->setText(moneyLabel(QString("скидка (%1%): ").arg(order.discount()), t.discount));
    if (promoPayLabel_) promoPayLabel_->setText(moneyLabel("к оплате: ", t.payable));

    if (receiptSummaryLabel_) {
        if (order.discount() > 0) {
            receiptSummaryLabel_->setText(QString("сумма %1 · скидка %2%: −%3")
                .arg(rub(t.subtotal))
                .arg(order.discount())
                .arg(rub(t.discount)));
        } else {
            receiptSummaryLabel_->setText(moneyLabel("сумма без скидки: ", t.subtotal));
        }
    }
}

void MainWindow::rebuildReceiptText() {
    if (receiptStatusLabel_) receiptStatusLabel_->setPlainText(" ");
    refreshOrderViews();
}

void MainWindow::printReceipt() {
    try {
        const auto& order = currentOrder();
        const auto t = order.totals();
        QString text = QString::fromStdString(makeReceipt(order, catalog_));
        if (order.discount() > 0 && discountPolicy_) {
            text += "\n";
            text += QString::fromStdString(discountPolicy_->name());
            text += "\n";
        }
        QPrinter printer(QPrinter::HighResolution);
        printer.setPageSize(QPageSize(QPageSize::A4));
        QPrintDialog dialog(&printer, this);
        dialog.setWindowTitle("Печать чека");
        if (dialog.exec() != QDialog::Accepted) return;
        QPainter painter(&printer);
        QFont font("Courier New", 12);
        painter.setFont(font);
        painter.drawText(QRectF(80, 80, printer.width() - 160, printer.height() - 160), Qt::AlignLeft | Qt::AlignTop, text);
        painter.end();
        if (receiptStatusLabel_) {
            receiptStatusLabel_->setDefaultTextColor(QColor("#2E7D57"));
            receiptStatusLabel_->setPlainText("Чек отправлен на печать.");
        }
    } catch (const std::exception& e) {
        if (receiptStatusLabel_) {
            receiptStatusLabel_->setDefaultTextColor(QColor("#C0395A"));
            receiptStatusLabel_->setPlainText(QString("Ошибка печати: %1").arg(e.what()));
        }
    }
}

void MainWindow::startNewOrder() {
    try {
        auto updated = orders_;
        const int id = static_cast<int>(updated.size()) + 1;
        updated.emplace_back(id);
        store_.save(updated);
        orders_.swap(updated);
        currentOrderIndex_ = static_cast<int>(orders_.size()) - 1;
        discountPolicy_ = std::make_unique<NoDiscount>();
        promoCode_.clear();
        if (promoEdit_) promoEdit_->clear();
        if (promoStatusLabel_) promoStatusLabel_->setPlainText(" ");
        refreshMenu();
        refreshOrderViews();
        setStatusMessage("Создан новый заказ.");
        showMenuScreen();
    } catch (const std::exception& e) {
        QMessageBox::warning(this, "Новый заказ", e.what());
    }
}

} // namespace cafe
