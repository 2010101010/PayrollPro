#pragma once
#include <QString>

namespace pp {

// Hasil operasi service. 'message' aman ditampilkan ke pengguna (tidak berisi detail SQL).
struct Result {
    bool ok = false;
    QString code;
    QString message;

    static Result success(const QString& msg = QString()) {
        return Result{true, QStringLiteral("OK"), msg};
    }
    static Result fail(const QString& code, const QString& msg) {
        return Result{false, code, msg};
    }
    explicit operator bool() const { return ok; }
};

} // namespace pp
