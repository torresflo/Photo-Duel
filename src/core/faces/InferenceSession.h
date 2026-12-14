#pragma once

#include <QByteArray>
#include <QHash>
#include <QList>
#include <QString>

#include <memory>

namespace Ort {
struct Env;
struct Session;
}

class InferenceSession
{
public:
    explicit InferenceSession(const QString& modelPath);
    ~InferenceSession();

    bool isValid() const;
    QHash<QByteArray, QList<float>> run(const QList<float>& input, const QList<qint64>& inputShape) const;

private:
    std::unique_ptr<Ort::Session> m_session;
    QByteArray m_inputName;
    QList<QByteArray> m_outputNames;

    static Ort::Env& environment();
    void readNames();
};
