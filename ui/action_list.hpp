#pragma once

#include <functional>
#include <QApplication>
#include <QKeyEvent>
#include <QListWidget>
#include <QMouseEvent>
#include <QPainter>

namespace loo_ui
{
class ActionList final : public QListWidget
{
    QPersistentModelIndex held_;

public:
    enum Role
    {
        Group = Qt::UserRole + 30,
        Collapsed,
        Symbol,
        Picker
    };
    std::function<void ( QListWidgetItem*, QPoint )> dropped;
    void                                             search ( const QString& query )
    {
        const auto word      = query.trimmed ();
        bool       collapsed = false, matchGroup = false;
        for ( int i = 0; i < count (); ++i )
        {
            auto* entry = item ( i );
            if ( entry->data ( Group ).toBool () )
            {
                collapsed  = entry->data ( Collapsed ).toBool ();
                matchGroup = entry->text ().contains ( word, Qt::CaseInsensitive );
                entry->setHidden ( !word.isEmpty () );
            }
            else
            {
                const bool matches =
                    matchGroup || ( entry->text () + " " + entry->toolTip () ).contains ( word, Qt::CaseInsensitive );
                entry->setHidden ( word.isEmpty () ? collapsed : !matches );
            }
        }
    }
    void group ( const QString& caption )
    {
        auto* entry = new QListWidgetItem ( caption, this );
        entry->setData ( Group, true );
        entry->setFlags ( Qt::ItemIsEnabled );
    }
    static void paintSymbol ( QPainter* p, const QRect& r, const QString& symbol )
    {
        p->save ();
        p->setPen ( QColor ( "#a1a1a1" ) );
        for ( int x : { 12, 17 } )
            for ( int y : { -5, 0, 5 } )
            {
                p->setPen ( QPen ( QColor ( "#8b8b8b" ), 2.6, Qt::SolidLine, Qt::RoundCap ) );
                p->drawPoint ( r.left () + x, r.center ().y () + y );
            }
        auto font = p->font ();
        font.setPixelSize ( 20 );
        p->setFont ( font );
        p->setPen ( QColor ( "#dedede" ) );
        p->drawText ( r.adjusted ( 26, 0, 0, 0 ).left (), r.top (), 28, r.height (), Qt::AlignCenter, symbol );
        p->restore ();
    }

protected:
    void keyPressEvent ( QKeyEvent* event ) override
    {
        if ( ( event->key () == Qt::Key_Return || event->key () == Qt::Key_Enter ) && currentItem () )
        {
            emit itemClicked ( currentItem () );
            return;
        }
        QListWidget::keyPressEvent ( event );
    }
    void mousePressEvent ( QMouseEvent* e ) override
    {
        const auto pt    = e->position ().toPoint ();
        auto       index = indexAt ( pt );
        if ( e->button () == Qt::LeftButton && pt.x () < 29 && index.data ( Symbol ).isValid () )
        {
            held_ = index;
            viewport ()->setCursor ( Qt::ClosedHandCursor );
            return;
        }
        QListWidget::mousePressEvent ( e );
    }
    void mouseMoveEvent ( QMouseEvent* e ) override
    {
        if ( held_.isValid () )
            return;
        const auto pt = e->position ().toPoint ();
        viewport ()->setCursor (
            pt.x () < 29 && indexAt ( pt ).data ( Symbol ).isValid () ? Qt::OpenHandCursor : Qt::PointingHandCursor
        );
        QListWidget::mouseMoveEvent ( e );
    }
    void mouseReleaseEvent ( QMouseEvent* e ) override
    {
        if ( held_.isValid () && e->button () == Qt::LeftButton )
        {
            auto* entry = item ( held_.row () );
            held_       = QModelIndex ();
            viewport ()->setCursor ( Qt::PointingHandCursor );
            if ( dropped && entry )
                dropped ( entry, e->globalPosition ().toPoint () );
            return;
        }
        QListWidget::mouseReleaseEvent ( e );
    }
};
} // namespace loo_ui
