#pragma once

#include <QSyntaxHighlighter>
#include <QRegularExpression>
#include <vector>

namespace logicpp::gui {

class VerilogSyntaxHighlighter : public QSyntaxHighlighter {
    Q_OBJECT

public:
    explicit VerilogSyntaxHighlighter(QTextDocument* parent = nullptr);

protected:
    void highlightBlock(const QString& text) override;

private:
    struct HighlightingRule {
        QRegularExpression pattern;
        QTextCharFormat format;
    };
    std::vector<HighlightingRule> rules_;

    QRegularExpression comment_start_expression_;
    QRegularExpression comment_end_expression_;
    QTextCharFormat multi_line_comment_format_;
};

} // namespace logicpp::gui
