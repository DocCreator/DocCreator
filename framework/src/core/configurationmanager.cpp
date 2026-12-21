#include "configurationmanager.h"

#include <QCoreApplication>
#include <QSettings>

namespace Core {
QSettings *ConfigurationManager::_settings = nullptr;

namespace {
  //whether _settings has no parent, and is deleted here
  bool s_owned = false;
  bool s_postRoutineAdded = false;
}

/*
  B: the settings without a parent (those of main()) were never deleted,
  and another initialize() leaked the previous ones. QSettings writes its
  changes when it is deleted, or from the event loop afterwards: a change
  made just before the application quit could be lost. They are deleted
  by another initialize(), or with the QCoreApplication. Settings with a
  parent are left to it, and forgotten here when it deletes them.
*/
void
ConfigurationManager::initialize(const QString &file, QObject *parent)
{
  release();
  _settings = new QSettings(file, QSettings::IniFormat, parent);
  s_owned = (parent == nullptr);
  if (!s_owned) {
    QObject::connect(_settings, &QObject::destroyed, [](QObject *settings) {
      if (_settings == settings) {
        _settings = nullptr;
      }
    });
  }
  else if (!s_postRoutineAdded) {
    qAddPostRoutine(&ConfigurationManager::release);
    s_postRoutineAdded = true;
  }
}

void
ConfigurationManager::release()
{
  if (s_owned) {
    delete _settings;
  }
  _settings = nullptr;
  s_owned = false;
}

QVariant
ConfigurationManager::get(const QString &group, const QString &key)
{
  QVariant value;
  QString realKey = group;
  realKey.append('/').append(key);
  if (_settings != nullptr && _settings->contains(realKey)) {
    value = _settings->value(realKey);
  }
  return value;
}

void
ConfigurationManager::set(const QString &group,
                          const QString &key,
                          const QVariant &value)
{
  QString realKey = group;
  realKey.append('/').append(key);
  if (_settings != nullptr) {
    _settings->setValue(realKey, value);
  }
}
} //namespace Core
