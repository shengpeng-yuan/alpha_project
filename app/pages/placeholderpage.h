#ifndef PLACEHOLDERPAGE_H
#define PLACEHOLDERPAGE_H

#include <QWidget>

class PlaceholderPage : public QWidget
{
    Q_OBJECT

public:
    explicit PlaceholderPage(const QString &title, const QString &hint,
                             QWidget *parent = nullptr);
};

#endif // PLACEHOLDERPAGE_H
