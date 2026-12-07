#include "regex_rule.h"

namespace seb::browser::filters::rules {

RegexRule::RegexRule(const QString &expression)
    : expression_(expression, QRegularExpression::CaseInsensitiveOption)
{
}

bool RegexRule::isValid() const
{
    return expression_.isValid();
}

bool RegexRule::isMatch(const QUrl &url) const
{
    // Like the Windows client, match against the complete (encoded) URL. QUrl refuses
    // to build a full URL with FullyDecoded and returns an empty string instead.
    return expression_.match(url.toString(QUrl::FullyEncoded)).hasMatch();
}

}  // namespace seb::browser::filters::rules
