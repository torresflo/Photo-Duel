#include "faces/InferenceSession.h"

#include <QFile>

#include <onnxruntime_cxx_api.h>

#include <vector>

InferenceSession::InferenceSession(const QString& modelPath)
{
    QFile file(modelPath);
    if (!file.open(QIODevice::ReadOnly))
        return;
    const QByteArray model = file.readAll();
    try {
        // Photos are analyzed in parallel: each inference runs on the thread that asks for it.
        Ort::SessionOptions options;
        options.SetIntraOpNumThreads(1);
        options.SetInterOpNumThreads(1);
        options.AddConfigEntry("session.intra_op.allow_spinning", "0");
        m_session = std::make_unique<Ort::Session>(environment(), model.constData(), size_t(model.size()), options);
        readNames();
    } catch (const Ort::Exception&) {
        m_session.reset();
    }
}

InferenceSession::~InferenceSession() = default;

bool InferenceSession::isValid() const
{
    return m_session != nullptr;
}

QHash<QByteArray, QList<float>> InferenceSession::run(const QList<float>& input, const QList<qint64>& inputShape) const
{
    QHash<QByteArray, QList<float>> outputsByName;
    if (!m_session)
        return outputsByName;
    try {
        const Ort::MemoryInfo memory = Ort::MemoryInfo::CreateCpu(OrtArenaAllocator, OrtMemTypeDefault);
        const Ort::Value tensor = Ort::Value::CreateTensor<float>(
            memory, const_cast<float*>(input.constData()), size_t(input.size()), inputShape.constData(), size_t(inputShape.size()));
        const char* inputName = m_inputName.constData();
        std::vector<const char*> outputNames;
        for (const QByteArray& name : m_outputNames)
            outputNames.push_back(name.constData());

        const std::vector<Ort::Value> outputs = m_session->Run(Ort::RunOptions{nullptr}, &inputName, &tensor, 1,
                                                               outputNames.data(), outputNames.size());
        for (size_t index = 0; index < outputs.size(); ++index) {
            const float* values = outputs[index].GetTensorData<float>();
            const size_t count = outputs[index].GetTensorTypeAndShapeInfo().GetElementCount();
            outputsByName.insert(m_outputNames[qsizetype(index)], QList<float>(values, values + count));
        }
    } catch (const Ort::Exception&) {
        outputsByName.clear();
    }
    return outputsByName;
}

Ort::Env& InferenceSession::environment()
{
    static Ort::Env environment(ORT_LOGGING_LEVEL_ERROR, "PhotoDuel");
    return environment;
}

void InferenceSession::readNames()
{
    Ort::AllocatorWithDefaultOptions allocator;
    m_inputName = m_session->GetInputNameAllocated(0, allocator).get();
    for (size_t index = 0; index < m_session->GetOutputCount(); ++index)
        m_outputNames.append(m_session->GetOutputNameAllocated(index, allocator).get());
}
