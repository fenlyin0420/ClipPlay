#include "UiLanguage.h"

#include <QApplication>
#include <QLibraryInfo>
#include <QLocale>
#include <QSettings>

namespace {

using Language = UiLanguage::Language;

Language preferredLanguage()
{
    const QString saved = QSettings().value("appearance/language").toString();
    if (saved == "en")
        return Language::English;
    if (saved == "zh")
        return Language::Chinese;

    const auto preferred = QLocale::system().uiLanguages();
    for (const QString &tag : preferred) {
        const auto language = QLocale(tag).language();
        if (language == QLocale::Chinese)
            return Language::Chinese;
        if (language == QLocale::English)
            return Language::English;
    }
    return Language::English;
}

}

UiLanguage::UiLanguage(QApplication &app) : m_app(app)
{
    if (!m_english.load(QStringLiteral(":/i18n/clipplay_en.qm")))
        qWarning("The embedded English translation could not be loaded.");

    const auto qtCatalog = QStringLiteral("qtbase_zh_CN.qm");
    const bool qtCatalogLoaded =
        m_qtChinese.load(QStringLiteral(":/qt/translations/qtbase_zh_CN.qm")) ||
        m_qtChinese.load(qtCatalog, m_app.applicationDirPath() + "/translations") ||
        m_qtChinese.load(qtCatalog, QLibraryInfo::path(QLibraryInfo::TranslationsPath));
    if (!qtCatalogLoaded)
        qWarning("The Qt Chinese translation could not be loaded.");
    apply(preferredLanguage());
}

UiLanguage::~UiLanguage()
{
    m_app.removeTranslator(&m_english);
    m_app.removeTranslator(&m_qtChinese);
}

void UiLanguage::setLanguage(Language language)
{
    QSettings().setValue("appearance/language", language == Language::English ? "en" : "zh");
    if (language != m_current) {
        apply(language);
        emit changed();
    }
}

void UiLanguage::apply(Language language)
{
    m_current = language;
    m_app.setApplicationDisplayName(language == Language::English
                                        ? QStringLiteral("ClipPlay") : QStringLiteral("剪播"));
    if (language == Language::English) {
        m_app.removeTranslator(&m_qtChinese);
        m_app.installTranslator(&m_english);
    } else {
        m_app.removeTranslator(&m_english);
        m_app.installTranslator(&m_qtChinese);
    }
}
