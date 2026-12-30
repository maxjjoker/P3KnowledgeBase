#pragma once
class QWidget;
namespace p3 { class SqlProbe; }
void showSqlDiagnostics(QWidget* parent, const p3::SqlProbe& index, bool current);
