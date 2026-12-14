#include "mainwindow.hpp"

#include <QApplication>
#include <QGraphicsView>
#include <QLineEdit>
#include <QMouseEvent>
#include <QPixmap>
#include <QTimer>

int main(int argc, char* argv[]) {
    QApplication app(argc, argv);
    cafe::MainWindow window;
    window.resize(1320, 840);
    if (!qEnvironmentVariableIsEmpty("CAFE_DESIGN_SIZE")) {
        window.resize(3799, 2358);
    }
    window.show();

    // Служебные режимы для проверки интерфейса при разработке.
    const QByteArray search = qgetenv("CAFE_SEARCH");
    if (!search.isEmpty()) {
        QTimer::singleShot(250, [&window, search]() {
            for (QWidget* widget : QApplication::allWidgets()) {
                if (widget->objectName() != "searchEdit") continue;
                if (auto* edit = qobject_cast<QLineEdit*>(widget)) {
                    edit->setText(QString::fromUtf8(search));
                }
            }
        });
    }

    const QByteArray page = qgetenv("CAFE_PAGE");
    if (!page.isEmpty()) {
        QTimer::singleShot(300, [&window, page]() {
            if (page == "1") QMetaObject::invokeMethod(&window, "showPromoScreen");
            if (page == "2") QMetaObject::invokeMethod(&window, "showReceiptScreen");
        });
    }

    const QByteArray promo = qgetenv("CAFE_PROMO");
    if (!promo.isEmpty()) {
        QTimer::singleShot(500, [&window, promo]() {
            for (QWidget* widget : QApplication::allWidgets()) {
                if (widget->objectName() != "promoEdit") continue;
                if (auto* edit = qobject_cast<QLineEdit*>(widget)) {
                    edit->setText(QString::fromUtf8(promo));
                }
            }
            QMetaObject::invokeMethod(&window, "applyPromo");
        });
    }

    const QByteArray clicks = qgetenv("CAFE_CLICK");
    if (!clicks.isEmpty()) {
        QTimer::singleShot(900, [&window, clicks]() {
            auto* view = window.findChild<QGraphicsView*>();
            for (QGraphicsView* candidate : window.findChildren<QGraphicsView*>()) {
                if (candidate->isVisible() && candidate->viewport()->width() > 200) {
                    view = candidate;
                    break;
                }
            }
            if (!view) return;
            for (const QByteArray& pair : clicks.split(';')) {
                const QList<QByteArray> xy = pair.split(',');
                if (xy.size() != 2) continue;
                const QPoint pos = view->mapFromScene(QPointF(xy[0].toDouble(), xy[1].toDouble()));
                const QPoint global = view->viewport()->mapToGlobal(pos);
                QMouseEvent press(QEvent::MouseButtonPress, pos, global, Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
                QMouseEvent release(QEvent::MouseButtonRelease, pos, global, Qt::LeftButton, Qt::NoButton, Qt::NoModifier);
                QApplication::sendEvent(view->viewport(), &press);
                QApplication::sendEvent(view->viewport(), &release);
            }
        });
    }

    const QByteArray shotPath = qgetenv("CAFE_SCREENSHOT");
    if (!shotPath.isEmpty()) {
        QTimer::singleShot(1600, [&window, shotPath]() {
            const QPixmap pix = window.grab();
            pix.save(QString::fromUtf8(shotPath));
            QApplication::quit();
        });
    }

    return app.exec();
}
