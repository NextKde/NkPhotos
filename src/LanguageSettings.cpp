// SPDX-License-Identifier: GPL-3.0-only
#include "LanguageSettings.h"
#include <QCoreApplication>
#include <QLibraryInfo>
#include <QLocale>

LanguageSettings::LanguageSettings(const QString &overrideLanguage,
                                   const QString &translationDirectory,
                                   QObject *parent)
    : QObject(parent),
      m_language(m_settings.value("language", "system").toString()) {
  if (!supported(m_language))
    m_language = "system";
  m_activeLanguage =
      resolve(overrideLanguage.isEmpty() ? m_language : overrideLanguage,
              QLocale::system().uiLanguages());
  const QString qtTranslations =
      QLibraryInfo::path(QLibraryInfo::TranslationsPath);
  if (m_activeLanguage == "zh_CN") {
    if (m_qtBase.load("qtbase_zh_CN", qtTranslations))
      QCoreApplication::installTranslator(&m_qtBase);
    if (m_qtDeclarative.load("qtdeclarative_zh_CN", qtTranslations))
      QCoreApplication::installTranslator(&m_qtDeclarative);
    if (m_application.load("nkphotos_zh_CN", translationDirectory))
      QCoreApplication::installTranslator(&m_application);
  } else {
    // English plural forms also need a catalog; the source alone cannot choose
    // item/items.
    if (m_application.load("nkphotos_en", translationDirectory))
      QCoreApplication::installTranslator(&m_application);
  }
  // Interface language does not override the user's regional number/date
  // formats.
}

bool LanguageSettings::supported(const QString &language) {
  return language == "system" || language == "en" || language == "zh_CN";
}

QString LanguageSettings::resolve(const QString &language,
                                  const QStringList &systemLanguages) {
  if (language == "en" || language == "zh_CN")
    return language;
  for (const auto &name : systemLanguages) {
    const QLocale locale(name);
    if (locale.language() == QLocale::Chinese) {
      // Never substitute Simplified Chinese for a Traditional Chinese
      // preference.
      return locale.script() == QLocale::SimplifiedHanScript ? "zh_CN" : "en";
    }
    if (locale.language() == QLocale::English ||
        locale.language() == QLocale::C)
      return "en";
  }
  return "en";
}

bool LanguageSettings::save(const QString &language) {
  if (!supported(language))
    return false;
  m_settings.setValue("language", language);
  m_settings.sync();
  if (m_settings.status() != QSettings::NoError) {
    m_message = tr("The language preference could not be saved.");
    emit changed();
    return false;
  }
  m_language = language;
  m_message.clear();
  emit changed();
  return true;
}
