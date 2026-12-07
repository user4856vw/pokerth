#pragma once
#include <QSettings>
namespace HistoricalPreference {
constexpr int undecided=0, retain=1, disable=2;
inline QString key(){return QStringLiteral("historicalReferencePreferenceV1");}
inline int read(QSettings& settings){
    bool ok=false;
    const int value=settings.value(key(),undecided).toInt(&ok);
    return ok&&value>=undecided&&value<=disable?value:undecided;
}
inline bool save(QSettings& settings,int requested){
    if(requested!=retain&&requested!=disable)return false;
    settings.setValue(key(),requested);
    settings.sync();
    return settings.status()==QSettings::NoError;
}
inline bool permitsLookup(int preference){return preference==retain;}
}
