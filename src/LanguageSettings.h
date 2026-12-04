// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <QObject>
#include <QSettings>
#include <QTranslator>

class LanguageSettings : public QObject {
  Q_OBJECT
  Q_PROPERTY(QString language READ language NOTIFY changed)
  Q_PROPERTY(QString activeLanguage READ activeLanguage CONSTANT)
  Q_PROPERTY(QString message READ message NOTIFY changed)
public:
  explicit LanguageSettings(
      const QString &overrideLanguage = {},
      const QString &translationDirectory = QStringLiteral(":/i18n"),
      QObject *parent = nullptr);
  QString language() const { return m_language; }
  QString activeLanguage() const { return m_activeLanguage; }
  QString message() const { return m_message; }
  Q_INVOKABLE bool save(const QString &language);
  static bool supported(const QString &language);
  static QString resolve(const QString &language,
                         const QStringList &systemLanguages);
signals:
  void changed();

private:
  QSettings m_settings;
  QString m_language, m_activeLanguage, m_message;
  QTranslator m_qtBase, m_qtDeclarative, m_application;
};
