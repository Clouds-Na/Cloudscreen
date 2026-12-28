#pragma once
#include <QString>

// A nonempty test path substitutes an isolated INI file for the Windows Run value.
class LoginStart {
public:
    enum State { Off, Current, Moved, Foreign, Unavailable };
    explicit LoginStart(QString testPath={}):fixture(testPath){}
    State state(QString *raw=nullptr) const;
    QString set(bool enabled);
    QString restore(const QString &value);
    static QString command();
private:
    QString fixture;
};
