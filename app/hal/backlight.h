#ifndef BACKLIGHT_H
#define BACKLIGHT_H

#include <QString>

class Backlight
{
public:
    Backlight();

    bool isValid() const { return !basePath_.isEmpty(); }
    int maxBrightness() const;
    int brightness() const;
    void setBrightness(int value);

private:
    QString basePath_;
};

#endif // BACKLIGHT_H
