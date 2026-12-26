#include "device_canvas.hpp"

#include "assets.hpp"

#include <algorithm>
#include <array>
#include <QFontMetrics>
#include <QPainter>
#include <QPainterPath>
#include <QPushButton>
#include <QResizeEvent>
#include <span>

namespace loo_ui
{
namespace
{
const QColor background ( "#191919" ), surface ( "#000000" ), hoverSurface ( "#141414" ), accent ( "#00ead0" );
struct Point
{
    double      x, y;
    int         align, width;
    const char* caption;
};
constexpr std::array buttonPoints{
    Point{ .725, .17, 1, 92, "滚轮按钮" },
    Point{ .775, .385, 1, 92, "顶部按钮" },
    Point{ .545, .515, 1, 100, "拇指滚轮" },
    Point{ .395, .435, -1, 92, "前进按钮" },
    Point{ .455, .595, 0, 92, "后退按钮" },
    Point{ .185, .58, -1, 96, "拇指按钮" }
};
constexpr std::array pointerPoints{
    Point{ .725, .17, 1, 146, "滚轮" },
    Point{ .735, .55, 1, 134, "指针速度" },
    Point{ .545, .515, -1, 134, "拇指滚轮" }
};
std::span<const Point> points ( DeviceMode mode )
{
    return mode == DeviceMode::Buttons ? std::span<const Point> ( buttonPoints )
                                       : std::span<const Point> ( pointerPoints );
}

class ControlButton final : public QPushButton
{
public:
    explicit ControlButton ( bool dot, QWidget* parent )
        : QPushButton ( parent )
        , dot_ ( dot )
    {
        setCursor ( Qt::PointingHandCursor );
        setFocusPolicy ( Qt::StrongFocus );
        setAutoDefault ( false );
        if ( dot_ )
            setStyleSheet ( QStringLiteral ( "QPushButton{background:transparent;border:0;padding:0;}" ) );
    }
    QString title, detail;
    bool    active{};
    int     cardWidth ( int minimum ) const
    {
        QFont heading = font ();
        heading.setWeight ( QFont::Medium );
        heading.setPixelSize ( 12 );
        QFont body = font ();
        body.setWeight ( QFont::DemiBold );
        body.setPixelSize ( 13 );
        int width = minimum;
        for ( const auto& line : title.split ( '\n' ) )
            width = std::max ( width, QFontMetrics ( heading ).horizontalAdvance ( line ) + 28 );
        for ( const auto& line : detail.split ( '\n' ) )
            width = std::max ( width, QFontMetrics ( body ).horizontalAdvance ( line ) + 28 );
        return std::min ( width, 216 );
    }
    int cardHeight ( int width ) const
    {
        QFont heading = font ();
        heading.setWeight ( QFont::Medium );
        heading.setPixelSize ( 12 );
        QFont body = font ();
        body.setWeight ( QFont::DemiBold );
        body.setPixelSize ( 13 );
        const int titleHeight = std::min (
            QFontMetrics ( heading )
                .boundingRect ( QRect ( 0, 0, width - 28, 1000 ), Qt::TextWordWrap, title )
                .height (),
            QFontMetrics ( heading ).height () * 2
        );
        const int detailHeight =
            detail.isEmpty () ? 0
                              : std::min (
                                    QFontMetrics ( body )
                                        .boundingRect ( QRect ( 0, 0, width - 28, 1000 ), Qt::TextWordWrap, detail )
                                        .height (),
                                    QFontMetrics ( body ).height () * 4
                                ) + 3;
        return std::max ( 54, 22 + titleHeight + detailHeight );
    }

protected:
    void paintEvent ( QPaintEvent* ) override
    {
        QPainter p ( this );
        p.setRenderHint ( QPainter::Antialiasing );
        if ( dot_ )
        {
            p.setBrush ( QColor ( 0, 0, 0, 125 ) );
            p.setPen ( QPen ( active ? accent : QColor ( "#fbfbfb" ), 2 ) );
            p.drawEllipse ( QRectF ( rect () ).adjusted ( 7, 7, -7, -7 ) );
            if ( hasFocus () )
            {
                p.setBrush ( Qt::NoBrush );
                p.setPen ( QPen ( accent, 1, Qt::DashLine ) );
                p.drawEllipse ( QRectF ( rect () ).adjusted ( 2, 2, -2, -2 ) );
            }
            return;
        }
        const bool   hot = hasFocus () || underMouse ();
        const QRectF box = QRectF ( rect () ).adjusted ( 1, 1, -1, -1 );
        p.setBrush ( active ? accent : hot ? hoverSurface : surface );
        p.setPen ( hasFocus () ? QPen ( accent, 2 ) : Qt::NoPen );
        p.drawRoundedRect ( box, 5, 5 );
        p.setPen ( active ? QColor ( "#000000" ) : QColor ( "#d4d4d4" ) );
        QFont heading = font ();
        heading.setWeight ( QFont::Medium );
        heading.setPixelSize ( 12 );
        p.setFont ( heading );
        const QFontMetrics headingMetrics ( heading );
        const int          titleHeight = std::min (
            headingMetrics.boundingRect ( QRect ( 0, 0, width () - 28, 1000 ), Qt::TextWordWrap, title ).height (),
            headingMetrics.height () * 2
        );
        p.save ();
        p.setClipRect ( QRect ( 14, 10, width () - 28, titleHeight ) );
        p.drawText (
            QRect ( 14, 10, width () - 28, titleHeight ),
            Qt::AlignLeft | Qt::AlignTop | Qt::TextWordWrap,
            title
        );
        p.restore ();
        QFont body = font ();
        body.setWeight ( QFont::DemiBold );
        body.setPixelSize ( 13 );
        p.setFont ( body );
        p.setPen ( active ? QColor ( "#000000" ) : QColor ( "#ffffff" ) );
        p.drawText (
            QRect ( 14, 13 + titleHeight, width () - 28, height () - 22 - titleHeight ),
            Qt::AlignLeft | Qt::AlignTop | Qt::TextWordWrap,
            detail
        );
    }

private:
    bool dot_;
};
} // namespace

DeviceCanvas::DeviceCanvas ( QWidget* parent )
    : QWidget ( parent )
    , mouse_ ( assetPixmap ( QStringLiteral ( "side.png" ) ) )
{
    setObjectName ( QStringLiteral ( "deviceCanvas" ) );
    setMinimumSize ( minimumSizeHint () );
    setSizePolicy ( QSizePolicy::Expanding, QSizePolicy::Expanding );
    rebuild ();
}
QSize DeviceCanvas::sizeHint () const
{
    return { 740, 620 };
}
QSize DeviceCanvas::minimumSizeHint () const
{
    return { 460, 420 };
}
void DeviceCanvas::setMode ( DeviceMode mode )
{
    if ( mode_ == mode )
        return;
    mode_     = mode;
    selected_ = -1;
    labels_.clear ();
    rebuild ();
}
void DeviceCanvas::setSelected ( int index )
{
    selected_ = index >= 0 && index < cards_.size () ? index : -1;
    for ( int i = 0; i < cards_.size (); ++i )
    {
        for ( auto* button : { cards_[ i ], pins_[ i ] } )
        {
            static_cast<ControlButton*> ( button )->active = i == selected_;
            button->setChecked ( i == selected_ );
            button->update ();
        }
    }
    update ();
}
void DeviceCanvas::setLabels ( const QStringList& labels )
{
    labels_                       = labels;
    const auto        definitions = points ( mode_ );
    const QStringList defaults{
        QStringLiteral ( "中键" ),
        QStringLiteral ( "切换滚轮模式" ),
        QStringLiteral ( "音量升高/降低" ),
        QStringLiteral ( "前进" ),
        QStringLiteral ( "后退" ),
        QStringLiteral ( "手势" )
    };
    for ( int i = 0; i < cards_.size (); ++i )
    {
        auto*      card    = static_cast<ControlButton*> ( cards_[ i ] );
        const auto caption = QString::fromUtf8 ( definitions[ i ].caption );
        card->title        = caption;
        card->detail       = mode_ == DeviceMode::Buttons ? labels.value ( i, defaults.value ( i ) )
                                                          : labels.value ( i, QStringLiteral ( "未读取" ) );
        if ( mode_ == DeviceMode::Buttons && i == 5 )
            card->detail.replace ( QStringLiteral ( "手势 · " ), QStringLiteral ( "手势\n" ) );
        const auto description = card->title + QStringLiteral ( "\n" ) + card->detail;
        for ( auto* button : { cards_[ i ], pins_[ i ] } )
        {
            button->setText ( description );
            button->setToolTip ( description );
            button->setAccessibleName ( caption );
            button->setAccessibleDescription ( description );
            button->update ();
        }
    }
    arrange ();
}
void DeviceCanvas::rebuild ()
{
    qDeleteAll ( cards_ );
    qDeleteAll ( pins_ );
    cards_.clear ();
    pins_.clear ();
    anchors_.clear ();
    const auto definitions = points ( mode_ );
    for ( int i = 0; i < static_cast<int> ( definitions.size () ); ++i )
    {
        auto* card = new ControlButton ( false, this );
        auto* pin  = new ControlButton ( true, this );
        card->setObjectName ( QStringLiteral ( "hotspot_%1" ).arg ( i ) );
        pin->setObjectName ( QStringLiteral ( "devicePin_%1" ).arg ( i ) );
        for ( auto* button : { card, pin } )
        {
            button->setCheckable ( true );
            connect (
                button,
                &QPushButton::clicked,
                this,
                [ this, i ]
                {
                    activate ( i );
                }
            );
            button->show ();
        }
        cards_.append ( card );
        pins_.append ( pin );
        pin->raise ();
        if ( i )
            QWidget::setTabOrder ( cards_[ i - 1 ], card );
    }
    setLabels ( labels_ );
    setSelected ( selected_ );
    for ( auto* pin : pins_ )
        pin->raise ();
}
void DeviceCanvas::activate ( int index )
{
    setSelected ( index );
    if ( selected )
        selected ( index );
}
void DeviceCanvas::resizeEvent ( QResizeEvent* event )
{
    QWidget::resizeEvent ( event );
    arrange ();
}
void DeviceCanvas::arrange ()
{
    const auto definitions = points ( mode_ );
    if ( cards_.isEmpty () )
        return;
    constexpr int margin = 12, gap = 8;
    const double  ratio = mouse_.isNull () ? 300.0 / 481.0 : double ( mouse_.width () ) / mouse_.height ();
    // Match the original native scene: image-centred labels sit beside their
    // physical controls, including the Back label underneath its pin. Wider
    // windows add breathing room instead of stretching leaders across the page.
    const double imageWidth =
        std::max ( 1.0, std::min ( { double ( width () - 220 ), 482.0 * ratio, double ( height () - 84 ) * ratio } ) );
    const double imageHeight = imageWidth / ratio;
    image_ = QRectF ( ( width () - imageWidth ) / 2, ( height () - imageHeight ) / 2, imageWidth, imageHeight );
    anchors_.clear ();
    QVector<QRect> positions;
    for ( int i = 0; i < cards_.size (); ++i )
    {
        anchors_.append ( QPointF (
            image_.left () + definitions[ i ].x * image_.width (),
            image_.top () + definitions[ i ].y * image_.height ()
        ) );
        pins_[ i ]->setGeometry ( qRound ( anchors_[ i ].x () ) - 14, qRound ( anchors_[ i ].y () ) - 14, 28, 28 );
        auto*      card = static_cast<ControlButton*> ( cards_[ i ] );
        const int  w = card->cardWidth ( definitions[ i ].width ), h = card->cardHeight ( w );
        const auto pin = anchors_[ i ];
        int        x   = qRound (
            definitions[ i ].align < 0    ? pin.x () - 22 - w
            : definitions[ i ].align == 0 ? pin.x () - w / 2 + 4
                                          : pin.x () + 22
        );
        const int y = qRound ( definitions[ i ].align == 0 ? pin.y () + 29 : pin.y () - h / 2 );
        x           = std::clamp ( x, margin, std::max ( margin, width () - margin - w ) );
        if ( definitions[ i ].align < 0 && x + w > qRound ( pin.x () ) - 22 )
            x = std::max ( margin, qRound ( pin.x () ) - 22 - w );
        if ( definitions[ i ].align > 0 && x < qRound ( pin.x () ) + 22 )
            x = std::min ( std::max ( margin, width () - margin - w ), qRound ( pin.x () ) + 22 );
        positions.append ( QRect ( x, std::clamp ( y, margin, std::max ( margin, height () - margin - h ) ), w, h ) );
    }
    QVector<int> order;
    for ( int i = 0; i < cards_.size (); ++i )
        order.append ( i );
    std::ranges::stable_sort (
        order,
        [ & ] ( int a, int b )
        {
            return positions[ a ].top () < positions[ b ].top ();
        }
    );
    for ( int n = 0; n < order.size (); ++n )
    {
        auto& box = positions[ order[ n ] ];
        for ( int previous = 0; previous < n; ++previous )
        {
            const auto& above = positions[ order[ previous ] ];
            if ( box.adjusted ( -gap, -gap, gap, gap ).intersects ( above ) )
                box.moveTop ( above.bottom () + gap + 1 );
        }
    }
    for ( int i = 0; i < cards_.size (); ++i )
    {
        auto&      box = positions[ i ];
        const auto pin = anchors_[ i ];
        if ( definitions[ i ].align < 0 && box.right () > qRound ( pin.x () ) - 22 )
            box.moveRight ( std::max ( margin + box.width () - 1, qRound ( pin.x () ) - 22 ) );
        if ( definitions[ i ].align > 0 && box.left () < qRound ( pin.x () ) + 22 )
            box.moveLeft (
                std::min ( std::max ( margin, width () - margin - box.width () ), qRound ( pin.x () ) + 22 )
            );
        box.moveTop ( std::clamp ( box.top (), margin, std::max ( margin, height () - margin - box.height () ) ) );
        cards_[ i ]->setGeometry ( box );
    }
    for ( auto* pin : pins_ )
        pin->raise ();
    update ();
}
void DeviceCanvas::paintEvent ( QPaintEvent* )
{
    QPainter p ( this );
    p.fillRect ( rect (), background );
    p.setRenderHint ( QPainter::Antialiasing );
    p.setRenderHint ( QPainter::SmoothPixmapTransform );
    if ( !mouse_.isNull () )
    {
        p.save ();
        p.translate ( image_.center () + QPointF ( image_.width () * .07, image_.height () * .10 ) );
        p.scale ( image_.width () * .61, image_.height () * .53 );
        p.rotate ( -16 );
        QRadialGradient shadow ( 0, 0, 1 );
        shadow.setColorAt ( 0, QColor ( 0, 0, 0, 175 ) );
        shadow.setColorAt ( .65, QColor ( 0, 0, 0, 95 ) );
        shadow.setColorAt ( 1, QColor ( 0, 0, 0, 0 ) );
        p.setBrush ( shadow );
        p.setPen ( Qt::NoPen );
        p.drawEllipse ( QPointF (), 1., 1. );
        p.restore ();
        p.drawPixmap ( image_, mouse_, QRectF ( mouse_.rect () ) );
    }
    // Subtle neutral transparent-black card drop shadows (no colored/blue glow)
    p.setPen ( Qt::NoPen );
    for ( const auto* card : cards_ )
    {
        if ( !card || !card->isVisible () )
            continue;
        const QRectF r ( card->geometry () );
        for ( int i = 3; i >= 1; --i )
        {
            const qreal spread = i * 4.0;
            const int   alpha  = i == 3 ? 22 : i == 2 ? 34 : 46;
            p.setBrush ( QColor ( 0, 0, 0, alpha ) );
            p.drawRoundedRect (
                r.adjusted ( -spread * 0.35, spread * 0.25, spread * 0.55, spread * 0.85 ),
                5 + i * 2,
                5 + i * 2
            );
        }
    }
}
} // namespace loo_ui
