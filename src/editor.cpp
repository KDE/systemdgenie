// SPDX-FileCopyrightText: 2025 Thomas Duckworth <tduck@filotimoproject.org>
// SPDX-License-Identifier: GPL-2.0-or-later

#include "editor.h"

#include <KAuth/Action>
#include <KAuth/ExecuteJob>
#include <KLocalizedString>
#include <KMessageWidget>
#include <KSeparator>
#include <KTextEditor/Document>
#include <KTextEditor/Editor>
#include <KTextEditor/View>

#include <QDialog>
#include <QDialogButtonBox>
#include <QLabel>
#include <QPushButton>
#include <QStyle>
#include <QVBoxLayout>

Editor::Editor(QObject *parent)
    : QObject(parent)
{
}

void Editor::openEditor(const QString &file, QWindow *parentWindow, bool userUnit)
{
    auto dlgEditor = new QDialog;
    dlgEditor->setAttribute(Qt::WA_DeleteOnClose);
    auto document = KTextEditor::Editor::instance()->createDocument(dlgEditor);
    dlgEditor->setWindowTitle(i18n("Editing %1", file.section(QLatin1Char('/'), -1)));
    dlgEditor->setMinimumSize(800, 600);

    auto editorView = document->createView(dlgEditor);

    QDialogButtonBox *buttonBox = new QDialogButtonBox(QDialogButtonBox::Save | QDialogButtonBox::Cancel, dlgEditor);
    connect(buttonBox, SIGNAL(rejected()), dlgEditor, SLOT(reject()));
    buttonBox->button(QDialogButtonBox::Save)->setEnabled(false);

    QLabel *lblFilePath = new QLabel(i18nc("Editing file: <path to the edited file>", "Editing file: <code>%1</code>", file));
    lblFilePath->setTextFormat(Qt::RichText);

    QVBoxLayout *vlayout = new QVBoxLayout(dlgEditor);
    vlayout->setContentsMargins(0, 0, 0, 0);
    vlayout->setSpacing(0);

    QVBoxLayout *lblFilepathLayout = new QVBoxLayout();
    lblFilepathLayout->addWidget(lblFilePath);
    lblFilepathLayout->setContentsMargins(6, 6, 6, 6);
    lblFilepathLayout->setSpacing(QStyle::PixelMetric::PM_LayoutVerticalSpacing);

    QVBoxLayout *buttonBoxLayout = new QVBoxLayout();
    buttonBoxLayout->addWidget(buttonBox);
    buttonBoxLayout->setContentsMargins(6, 6, 6, 6);
    buttonBoxLayout->setSpacing(QStyle::PixelMetric::PM_LayoutVerticalSpacing);

    vlayout->addLayout(lblFilepathLayout);
    vlayout->addWidget(new KSeparator());
    vlayout->addWidget(editorView);
    vlayout->addWidget(new KSeparator());
    vlayout->addLayout(buttonBoxLayout);

    // Read contents of unit file.
    if (!document->openUrl(QUrl::fromLocalFile(file))) {
        delete dlgEditor;
        Q_EMIT errorOccurred(i18n("Failed to open the unit file:\n%1", file));
        return;
    }

    connect(document, &KTextEditor::Document::textChanged, buttonBox, [buttonBox] {
        buttonBox->button(QDialogButtonBox::Save)->setEnabled(true);
    });

    connect(buttonBox, &QDialogButtonBox::accepted, dlgEditor, [this, dlgEditor, file, document, userUnit] {
        if (userUnit) {
            if (!document->save()) {
                Q_EMIT errorOccurred(i18n("Failed to save the unit file: %1", file));
            } else {
                dlgEditor->accept();
            }
            return;
        }

        // Declare a QVariantMap with arguments for the helper.
        QVariantMap helperArgs;
        helperArgs[QStringLiteral("file")] = file;
        helperArgs[QStringLiteral("contents")] = document->text();

        // Create the action.
        KAuth::Action action(QStringLiteral("org.kde.kcontrol.systemdgenie.saveunitfile"));
        action.setHelperId(QStringLiteral("org.kde.kcontrol.systemdgenie"));
        action.setArguments(helperArgs);

        dlgEditor->setEnabled(false);
        auto job = action.execute();
        connect(job, &KJob::result, dlgEditor, [this, dlgEditor, file](KJob *result) {
            if (result->error()) {
                dlgEditor->setEnabled(true);
                Q_EMIT errorOccurred(i18n("Unable to save %1: %2", file, result->errorString()));
                return;
            }
            dlgEditor->accept();
            if (!file.endsWith(QLatin1String(".conf"))) {
                Q_EMIT systemUnitSaved();
            }
        });
        job->start();
    });

    dlgEditor->winId();
    auto handle = dlgEditor->windowHandle();
    handle->setTransientParent(parentWindow);
    dlgEditor->show();
}

#include "moc_editor.cpp"
