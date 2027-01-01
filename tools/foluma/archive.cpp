#include "commands.hpp"
#include "project_archive.hpp"

#include <cstdio>

namespace foluma::cli
{
int archive(const QStringList &args)
{
    foluma::archive::Result result;
    if (args.size() >= 4 && args[0] == u"pack") {
        result = foluma::archive::pack(args[1], args[2], args.mid(4), args[3]);
    }
    else if (args.size() == 3 && args[0] == u"unpack") {
        result = foluma::archive::unpack(args[1], args[2]);
    }
    else {
        std::fputs("Expected 'archive pack ROOT DOCUMENT.md OUTPUT.zip [ASSET ...]' "
                   "or 'archive unpack INPUT.zip NEW_DIRECTORY'.\n",
                   stderr);
        return 2;
    }
    if (!result) {
        std::fputs(qUtf8Printable(result.error + '\n'), stderr);
        return 1;
    }
    return writeJson({{"document", result.document}});
}
} // namespace foluma::cli
