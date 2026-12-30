#pragma once

#include <p3/Sprint3.h>

namespace p3 {

class FileAttachmentStore final : public AttachmentStore
{
public:
    explicit FileAttachmentStore(const QString& libraryDir);

    [[nodiscard]] StorageResult<QString> importFile(const QString& sourcePath) override;
    [[nodiscard]] StorageResult<QString> resolve(const QString& relativePath) const override;

private:
    QString libraryDir_;
};

} // namespace p3
