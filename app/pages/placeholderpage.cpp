#include "placeholderpage.h"

#include <QLabel>
#include <QVBoxLayout>

PlaceholderPage::PlaceholderPage(const QString &title, const QString &hint, QWidget *parent)
    : QWidget(parent)
{
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(24, 20, 24, 12);
    layout->setSpacing(12);

    auto *titleLabel = new QLabel(title, this);
    titleLabel->setObjectName("pageTitle");

    auto *hintLabel = new QLabel(hint, this);
    hintLabel->setObjectName("pageHint");
    hintLabel->setWordWrap(true);

    layout->addWidget(titleLabel);
    layout->addWidget(hintLabel);
    layout->addStretch();
}
