#include "logicpp/gui/panels/verilog_syntax_highlighter.hpp"

namespace logicpp::gui {

VerilogSyntaxHighlighter::VerilogSyntaxHighlighter(QTextDocument* parent)
    : QSyntaxHighlighter(parent) {
    HighlightingRule rule;

    // Keywords
    QTextCharFormat keywordFormat;
    keywordFormat.setForeground(QColor(0, 102, 204));
    keywordFormat.setFontWeight(QFont::Bold);
    const QString keywordPatterns[] = {
        QStringLiteral("\\bmodule\\b"), QStringLiteral("\\bendmodule\\b"),
        QStringLiteral("\\binput\\b"), QStringLiteral("\\boutput\\b"), QStringLiteral("\\binout\\b"),
        QStringLiteral("\\bwire\\b"), QStringLiteral("\\breg\\b"), QStringLiteral("\\bparameter\\b"),
        QStringLiteral("\\bassign\\b"), QStringLiteral("\\balways\\b"), QStringLiteral("\\bposedge\\b"),
        QStringLiteral("\\bnegedge\\b"), QStringLiteral("\\bbegin\\b"), QStringLiteral("\\bend\\b"),
        QStringLiteral("\\bif\\b"), QStringLiteral("\\belse\\b"), QStringLiteral("\\bcase\\b"),
        QStringLiteral("\\bcasex\\b"), QStringLiteral("\\bcasez\\b"), QStringLiteral("\\bendcase\\b"),
        QStringLiteral("\\bdefault\\b"), QStringLiteral("\\binitial\\b")
    };
    for (const QString& pattern : keywordPatterns) {
        rule.pattern = QRegularExpression(pattern);
        rule.format = keywordFormat;
        rules_.push_back(rule);
    }

    // Numbers & Literals
    QTextCharFormat numberFormat;
    numberFormat.setForeground(QColor(180, 120, 0));
    rule.pattern = QRegularExpression(QStringLiteral("\\b[0-9]+('[bB|hH|dD|oO][0-9a-fA-F_xXzZ]+)?\\b"));
    rule.format = numberFormat;
    rules_.push_back(rule);

    // Strings
    QTextCharFormat stringFormat;
    stringFormat.setForeground(QColor(163, 21, 21));
    rule.pattern = QRegularExpression(QStringLiteral("\".*\""));
    rule.format = stringFormat;
    rules_.push_back(rule);

    // Single-line comment
    QTextCharFormat singleLineCommentFormat;
    singleLineCommentFormat.setForeground(QColor(0, 128, 0));
    singleLineCommentFormat.setFontItalic(true);
    rule.pattern = QRegularExpression(QStringLiteral("//[^\n]*"));
    rule.format = singleLineCommentFormat;
    rules_.push_back(rule);

    // Multi-line comment
    multi_line_comment_format_.setForeground(QColor(0, 128, 0));
    multi_line_comment_format_.setFontItalic(true);
    comment_start_expression_ = QRegularExpression(QStringLiteral("/\\*"));
    comment_end_expression_ = QRegularExpression(QStringLiteral("\\*/"));
}

void VerilogSyntaxHighlighter::highlightBlock(const QString& text) {
    for (const HighlightingRule& rule : rules_) {
        QRegularExpressionMatchIterator matchIterator = rule.pattern.globalMatch(text);
        while (matchIterator.hasNext()) {
            QRegularExpressionMatch match = matchIterator.next();
            setFormat(static_cast<int>(match.capturedStart()), static_cast<int>(match.capturedLength()), rule.format);
        }
    }

    setCurrentBlockState(0);

    int startIndex = 0;
    if (previousBlockState() != 1) {
        startIndex = static_cast<int>(text.indexOf(comment_start_expression_));
    }

    while (startIndex >= 0) {
        QRegularExpressionMatch match = comment_end_expression_.match(text, startIndex);
        int endIndex = static_cast<int>(match.capturedStart());
        int commentLength = 0;
        if (endIndex == -1) {
            setCurrentBlockState(1);
            commentLength = static_cast<int>(text.length() - startIndex);
        } else {
            commentLength = static_cast<int>(endIndex - startIndex + match.capturedLength());
        }
        setFormat(startIndex, commentLength, multi_line_comment_format_);
        startIndex = static_cast<int>(text.indexOf(comment_start_expression_, startIndex + commentLength));
    }
}

} // namespace logicpp::gui
