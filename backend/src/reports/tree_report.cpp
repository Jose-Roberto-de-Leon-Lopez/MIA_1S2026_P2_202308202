#include "../../include/reports/TreeReport.h"
#include "../../include/Structs.h"
#include "../../include/Utilities.h"
#include "../../include/Ext2Helper.h"
#include <cstring>
#include <sstream>
#include <fstream>
#include <filesystem>

static int32_t findPartStart(const MBR& mbr, const std::string& partId) {
    if (!partId.empty()) {
        for (int i = 0; i < 4; i++) {
            char idBuf[5] = {0};
            std::strncpy(idBuf, mbr.mbr_partitions[i].part_id, 4);
            if (partId == idBuf)
                return mbr.mbr_partitions[i].part_start;
        }
    }
    for (int i = 0; i < 4; i++)
        if (mbr.mbr_partitions[i].part_status[0] == '1')
            return mbr.mbr_partitions[i].part_start;
    return -1;
}

static void traverseTree(std::fstream& file, const SuperBlock& sb,
                          int32_t inodeIdx, std::ostringstream& dot,
                          int depth = 0) {
    if (depth > 20) return;

    Inode inode = Ext2Helper::readInode(file, sb, inodeIdx);

    std::string color = (inode.i_type == '0') ? "#89b4fa" : "#a6e3a1";
    std::string type  = (inode.i_type == '0') ? "DIR" : "FILE";

    char permBuf[4] = {0};
    std::strncpy(permBuf, inode.i_perm, 3);

    dot << "  inode" << inodeIdx
        << " [label=<\n"
        << "    <TABLE BORDER=\"1\" CELLBORDER=\"0\" CELLSPACING=\"2\">\n"
        << "      <TR><TD BGCOLOR=\"" << color << "\"><FONT COLOR=\"#1e1e2e\"><B>"
        << type << " [" << inodeIdx << "]</B></FONT></TD></TR>\n"
        << "      <TR><TD BGCOLOR=\"#1e1e2e\"><FONT COLOR=\"#cdd6f4\">perm: "
        << permBuf << "  uid: " << inode.i_uid << "</FONT></TD></TR>\n"
        << "    </TABLE>>]\n";

    if (inode.i_type != '0') return;

    for (int b = 0; b < 12; b++) {
        if (inode.i_block[b] == -1) continue;
        FolderBlock fb = Ext2Helper::readFolderBlock(file, sb, inode.i_block[b]);
        for (int j = 0; j < 4; j++) {
            if (fb.b_content[j].b_inodo == -1) continue;
            char nameBuf[13] = {0};
            std::strncpy(nameBuf, fb.b_content[j].b_name, 12);
            std::string name(nameBuf);
            if (name == "." || name == "..") continue;

            int32_t childIdx = fb.b_content[j].b_inodo;
            dot << "  inode" << inodeIdx << " -> inode" << childIdx
                << " [label=\"" << name << "\"]\n";
            traverseTree(file, sb, childIdx, dot, depth + 1);
        }
    }
}

std::string reportTree(const std::string& diskPath, const std::string& outPath,
                       const std::string& partId) {
    auto file = Utilities::OpenFile(diskPath);
    if (!file.is_open()) return "Error: no se pudo abrir " + diskPath;

    MBR mbr{}; file.seekg(0); file.read(reinterpret_cast<char*>(&mbr), sizeof(MBR));
    int32_t partStart = findPartStart(mbr, partId);
    if (partStart == -1) { file.close(); return "Error: no hay particion montada con ID " + partId; }

    SuperBlock sb = Ext2Helper::readSuperBlock(file, partStart);

    std::ostringstream dot;
    dot << "digraph TREE {\n";
    dot << "  node [shape=none margin=0]\n";
    dot << "  rankdir=TB\n";

    traverseTree(file, sb, 0, dot);

    dot << "}\n";
    file.close();

    std::filesystem::path out(outPath);
    std::filesystem::create_directories(out.parent_path());

    std::string dotFile = outPath + ".dot";
    std::ofstream dotOut(dotFile);
    if (!dotOut.is_open()) return "Error: no se pudo escribir " + dotFile;
    dotOut << dot.str(); dotOut.close();

    std::string cmd = "dot -Tjpg -o \"" + outPath + "\" \"" + dotFile + "\"";
    if (system(cmd.c_str()) != 0) return "Error: Graphviz fallo";
    return "REP TREE: reporte generado en " + outPath;
}
