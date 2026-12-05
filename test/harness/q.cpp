// Mirrors FNHTML::findMatch/resolveQuery: selector[@attr], iterate matches, sanitize.
#include <cstdio>
#include <fstream>
#include <sstream>
#include "Document.h"
#include "Selection.h"
#include "Node.h"
#include "fn_sanitize.h"
int main(int argc, char **argv) {
    std::stringstream ss; ss << std::ifstream(argv[1]).rdbuf();
    CDocument doc; doc.parse(ss.str());
    bool ascii = getenv("VERBATIM") == nullptr;
    for (int a = 2; a < argc; a++) {
        std::string q = argv[a], sel = q, attr;
        size_t at = q.rfind('@');
        if (at != std::string::npos) { sel = q.substr(0, at); attr = q.substr(at + 1);
            while (!sel.empty() && sel.back() == ' ') sel.pop_back(); }
        CSelection s = doc.find(sel);
        printf("== %s (%zu matches)\n", q.c_str(), s.nodeNum());
        for (size_t i = 0; i < s.nodeNum() && i < 20; i++) {
            CNode n = s.nodeAt(i);
            std::string v = attr.empty() ? n.text() : n.attribute(attr);
            if (ascii) v = fn_sanitize_ascii(v);
            printf("[%zu] '%s' (%zu bytes)\n", i, v.c_str(), v.size());
        }
    }
}
