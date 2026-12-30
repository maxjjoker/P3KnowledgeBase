#include "MainWindow.h"
#include "Client.h"
#include <QCoreApplication>
#include <QDir>
#include <QDialog>
#include <QLabel>
#include <QPushButton>
#include <QStatusBar>
#include <QTimer>
#include <QVBoxLayout>
#include <QTableWidget>
#include <QHeaderView>
#include <QMessageBox>

QWidget* MainWindow::backendPanel()
{
    auto* client=dynamic_cast<p3::Client*>(&m_store);
    if (!client) return nullptr;
    auto* button=new QPushButton(this);
    button->setObjectName("backendButton");
    button->setCursor(Qt::PointingHandCursor);
    button->setToolTip("查看后台进程、索引和最近请求。断开时点击重连。");
    const auto update=[button,client] {
        const bool live=client->online();
        const QString title=live ? QString("后台在线    ·    PID %1").arg(client->serverPid())
                                : QString("后台断开    ·    点击重连");
        if (title==button->text()) return;
        button->setText(title);
        button->setStyleSheet(live
            ? "QPushButton{background:#e4f6f0;color:#086650;border:1px solid #c4e9dd;border-radius:7px;padding:6px;font-size:13px;font-weight:bold} QPushButton:hover{background:#d2f2e6}"
            : "QPushButton{background:#fff1ed;color:#aa371b;border:1px solid #f6c9bc;border-radius:7px;padding:6px;font-size:13px;font-weight:bold}");
    };
    update();
    auto* timer=new QTimer(button);
    connect(timer,&QTimer::timeout,button,update);
    timer->start(500);
    connect(button,&QPushButton::clicked,this,[this,client,update] {
        if (!client->online()) {
            if (!client->connectService()) {
                QMessageBox::warning(this,"未能连接后台",client->errorMessage());
                return;
            }
            refreshSavedNotes("后台已重连，请核对当前笔记后保存",true);
            update();
            return;
        }
        QDialog dialog(this);
        dialog.setObjectName("backendDialog");
        dialog.setWindowTitle("后台服务");
        dialog.setMinimumWidth(600);
        dialog.setStyleSheet(R"(
          QDialog { background:white; }
          QLabel { color:#3e5673; font-size:14px; }
          QLabel#serviceTitle { font-size:22px; color:#132f54; font-weight:bold; }
          QLabel#summary { background:#edf4ff; color:#1e4fb3; padding:12px; border-radius:8px; font-weight:bold; }
          QTableWidget { background:white; alternate-background-color:#f5f8fc; color:#203c60; border:1px solid #e1e8f0; font-size:13px; }
          QHeaderView::section { background:#f0f4fa; color:#526986; border:none; padding:7px; font-size:13px; }
          QPushButton { padding:7px 15px; border:1px solid #c5d4ea; border-radius:7px; color:#21477b; background:white; }
          QPushButton#done { background:#245cda; color:white; }
        )");
        auto* layout=new QVBoxLayout(&dialog);
        layout->setContentsMargins(22,20,22,20);
        layout->setSpacing(12);
        auto label=[&](QString text,QString id) {
            auto* l=new QLabel;
            l->setTextFormat(Qt::PlainText);
            l->setObjectName(id);
            l->setText(text);
            l->setTextInteractionFlags(Qt::TextSelectableByMouse);
            layout->addWidget(l);
            return l;
        };
        label("本机后台服务","serviceTitle");
        auto* processes=label({},"processIds");
        auto* summary=label({},"summary");
        label("最近请求    ·    由服务端返回，按时间倒序排列","recent");
        auto* table=new QTableWidget(0,4);
        table->setObjectName("backendHistory");
        table->setHorizontalHeaderLabels({"序号","时间","操作","结果"});
        table->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
        table->horizontalHeader()->setSectionResizeMode(2,QHeaderView::Fixed);
        table->setColumnWidth(2,220);
        table->verticalHeader()->hide();
        table->verticalHeader()->setDefaultSectionSize(28);
        table->setEditTriggers(QAbstractItemView::NoEditTriggers);
        table->setSelectionMode(QAbstractItemView::NoSelection);
        table->setAlternatingRowColors(true);
        table->setShowGrid(false);
        table->setMinimumHeight(235);
        layout->addWidget(table);
        auto* path=label("知识库  "+QDir(client->library()).dirName()+"    ·    悬停查看完整路径","serviceLibrary");
        path->setToolTip(QDir::toNativeSeparators(client->library()));
        path->setWordWrap(true);
        auto* actions=new QHBoxLayout;
        auto* refresh=new QPushButton("重新查询");
        auto* close=new QPushButton("完成");
        close->setObjectName("done");
        actions->addWidget(refresh);
        auto* detach=new QPushButton("断开连接");
        detach->setObjectName("disconnectService");
        detach->setToolTip("保留当前草稿。断开后点击左侧后台按钮可重新连接。");
        actions->addWidget(detach);
        connect(detach,&QPushButton::clicked,&dialog,[&] {
            client->disconnectService();
            update();
            statusBar()->showMessage("后台已断开，草稿保留。点击左侧后台按钮重新连接。");
            dialog.accept();
        });
        actions->addStretch();
        actions->addWidget(close);
        layout->addLayout(actions);
        const QHash<QString,QString> names={{"create","新建笔记"},{"read","读取笔记"},{"update","保存笔记"},
            {"search","搜索"},{"sql","数据库自检"},{"snapshot","索引与图谱"},{"trash","移入回收站"},
            {"restore","恢复笔记"},{"trashList","查看回收站"},{"rename","改名与更新双链"},
            {"import","导入附件"},{"resolve","打开附件"},{"list","笔记列表"}};
        const auto render=[&] {
            auto info=client->inspect();
            update();
            table->setRowCount(0);
            if (info.isEmpty()) {
                processes->setText("后台已断开");
                summary->setText("关闭窗口后，点击左侧后台按钮重新连接。");
                return;
            }
            processes->setText(QString("前端 PID %1     /     P3Server PID %2     /     %3")
                .arg(QCoreApplication::applicationPid()).arg(info["pid"].toInteger())
                .arg(client->managed()?"自动启动":"独立启动"));
            summary->setText(info["indexed"].toInt()<0 ? "索引待刷新，请检查 SQLite 自检结果" :
                QString("已索引 %1 篇      ·      有效链接 %2 条      ·      已处理 %3 次请求")
                    .arg(info["indexed"].toInt()).arg(info["edges"].toInt()).arg(info["count"].toInteger()));
            for (auto v:info["events"].toArray()) {
                const auto e=v.toObject();
                const auto op=e["op"].toString();
                const QStringList cells{QString::number(e["n"].toInteger()),e["time"].toString(),
                    names.value(op,"其他")+"  /  "+op,e["ok"].toBool()?"成功":"失败"};
                const int row=table->rowCount();
                table->insertRow(row);
                for(int i=0;i<4;++i) {
                    auto* item=new QTableWidgetItem(cells[i]);
                    item->setTextAlignment(Qt::AlignCenter);
                    if (i==3) item->setForeground(QColor(e["ok"].toBool()?"#087359":"#b83720"));
                    table->setItem(row,i,item);
                }
            }
        };
        connect(refresh,&QPushButton::clicked,&dialog,render);
        connect(close,&QPushButton::clicked,&dialog,&QDialog::accept);
        render();
        dialog.exec();
    });
    return button;
}
