// draws pictures onto a device scaled below 1 with the built QtGui and reads how they were shrunk
#include <QImage>
#include <QPainter>
#include <cstdio>

// one pixel wide black and white stripes, which a shrink that drops columns keeps black and white
static QImage stripes(int side, qreal ratio)
{
    QImage image(side, side, QImage::Format_ARGB32_Premultiplied);
    for (int y = 0; y < side; y++)
        for (int x = 0; x < side; x++)
            image.setPixel(x, y, x % 2 ? 0xffffffff : 0xff000000);
    image.setDevicePixelRatio(ratio);
    return image;
}

static QImage device(qreal ratio)
{
    QImage image(48, 48, QImage::Format_ARGB32_Premultiplied);
    image.fill(0xff00ff00);
    image.setDevicePixelRatio(ratio);
    return image;
}

// pixels of the drawn row that are neither black, white nor the green background
static int greys(const QImage& image, int y)
{
    int count = 0;
    for (int x = 0; x < image.width(); x++) {
        const QRgb pixel = image.pixel(x, y);
        const bool plain = pixel == 0xff000000 || pixel == 0xffffffff || pixel == 0xff00ff00;
        count += !plain;
    }
    return count;
}

int main()
{
    // a picture made for scale 1 on a device at 0.75 is shrunk, and must be smoothed
    QImage small = device(0.75);
    { QPainter painter(&small); painter.drawImage(QPointF(0, 0), stripes(32, 1.0)); }
    const int smoothed = greys(small, 10);

    // the same picture on a device at 1 under a painter scaled to 0.75 keeps stock behaviour
    QImage whole = device(1.0);
    { QPainter painter(&whole); painter.scale(0.75, 0.75); painter.drawImage(QPointF(0, 0), stripes(32, 1.0)); }
    const int stock = greys(whole, 10);

    // a picture made for 0.75 lands pixel for pixel, also from a place between pixels
    QImage fitted = device(0.75);
    const QImage own = stripes(24, 0.75);
    { QPainter painter(&fitted); painter.drawImage(QPointF(2, 2), own); }
    int exact = 0;
    for (int x = 0; x < 24; x++)
        exact += fitted.pixel(2 + x, 10) == own.pixel(x, 8);

    // and a picture that is enlarged is left alone
    QImage grown = device(0.75);
    { QPainter painter(&grown); painter.drawImage(QRectF(0, 0, 48, 48), stripes(12, 1.0)); }
    const int enlarged = greys(grown, 10);

    const bool ok = smoothed >= 12 && stock == 0 && exact == 24 && enlarged == 0;
    std::printf("[shrink] smoothed=%d stock=%d exact=%d enlarged=%d\n", smoothed, stock, exact, enlarged);
    std::printf("[shrink] result=%s\n", ok ? "PASS" : "FAIL");
    return ok ? 0 : 1;
}
