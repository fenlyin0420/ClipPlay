#pragma once

#include <QObject>
#include <QTranslator>

class QApplication;

class UiLanguage : public QObject
{
    Q_OBJECT
public:
    enum class Language { Chinese, English };

    explicit UiLanguage(QApplication &app);
    ~UiLanguage() override;

    Language current() const { return m_current; }
    void setLanguage(Language language);

signals:
    void changed();

private:
    void apply(Language language);

    QApplication &m_app;
    QTranslator m_english;
    QTranslator m_qtChinese;
    Language m_current = Language::Chinese;
};
