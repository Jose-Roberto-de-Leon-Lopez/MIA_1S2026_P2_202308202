#include "../../include/reports/InodeReport.h"
#include "../../include/Structs.h"
#include "../../include/Utilities.h"
#include "../../include/Ext2Helper.h"
#include <cstring>
#include <ctime>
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

std::string reportInode(const std::string& diskPath, const std::string& outPath,
                        const std::string& partId) {
    auto file = Utilities::OpenFile(diskPath);
    if (!file.is_open()) return "Error: no se pudo abrir " + diskPath;

    MBR mbr{}; file.seekg(0); file.read(reinterpret_cast<char*>(&mbr), sizeof(MBR));
    int32_t partStart = findPartStart(mbr, partId);
    if (partStart == -1) { file.close(); return "Error: no hay particion montada con ID " + partId; }

    SuperBlock sb = Ext2Helper::readSuperBlock(file, partStart);

    std::ostringstream dot;
    dot << "digraph INODES {\n";
    dot << "  node [shape=none margin=0]\n";
    dot << "  rankdir=LR\n";
    dot << "  edge [fontsize=10]\n";

    for (int32_t i = 0; i < sb.s_inodes_count; i++) {
        char bit;
        file.seekg(sb.s_bm_inode_start + i);
        file.read(&bit, 1);
        if (bit != '1') continue;

        Inode inode = Ext2Helper::readInode(file, sb, i);

        char atime[32]={0}, ctime_s[32]={0}, mtime[32]={0};
        struct tm* t = localtime(&inode.i_atime);
        strftime(atime,   32, "%Y-%m-%d %H:%M:%S", t);
        t = localtime(&inode.i_ctime);
        strftime(ctime_s, 32, "%Y-%m-%d %H:%M:%S", t);
        t = localtime(&inode.i_mtime);
        strftime(mtime,   32, "%Y-%m-%d %H:%M:%S", t);

        char permBuf[4] = {0};
        std::strncpy(permBuf, inode.i_perm, 3);
        std::string typeStr  = (inode.i_type == '0') ? "Carpeta" : "Archivo";
        std::string hdrColor = (inode.i_type == '0') ? "#89b4fa" : "#a6e3a1";

        std::string blocks;
        for (int b = 0; b < 15; b++) {
            if (inode.i_block[b] == -1) continue;
            if (!blocks.empty()) blocks += ", ";
            blocks += std::to_string(inode.i_block[b]);
        }
        if (blocks.empty()) blocks = "ninguno";

        dot << "  inode" << i << " [label=<\n";
        dot << "    <TABLE BORDER=\"1\" CELLBORDER=\"1\" CELLSPACING=\"0\">\n";
        dot << "      <TR><TD COLSPAN=\"2\" BGCOLOR=\"" << hdrColor << "\">"
            << "<FONT COLOR=\"#1e1e2e\"><B>Inodo " << i << " - " << typeStr
            << "</B></FONT></TD></TR>\n";

        auto row = [&](const std::string& k, const std::string& v) {
            dot << "      <TR>"
                << "<TD BGCOLOR=\"#1e1e2e\"><FONT COLOR=\"#cdd6f4\">" << k << "</FONT></TD>"
                << "<TD BGCOLOR=\"#1e1e2e\"><FONT COLOR=\"#a6e3a1\">" << v << "</FONT></TD>"
                << "</TR>\n";
        };

        row("uid",    std::to_string(inode.i_uid));
        row("gid",    std::to_string(inode.i_gid));
        row("size",   std::to_string(inode.i_s) + " bytes");
        row("atime",  atime);
        row("ctime",  ctime_s);
        row("mtime",  mtime);
        row("perm",   std::string(permBuf));
        row("blocks", blocks);

        dot << "    </TABLE>>]\n";
    }

    for (int32_t i = 0; i < sb.s_inodes_count; i++) {
        char bit;
        file.seekg(sb.s_bm_inode_start + i);
        file.read(&bit, 1);
        if (bit != '1') continue;

        Inode inode = Ext2Helper::readInode(file, sb, i);
        if (inode.i_type != '0') continue;

        for (int b = 0; b < 12; b++) {
            if (inode.i_block[b] == -1) continue;
            FolderBlock fb = Ext2Helper::readFolderBlock(file, sb, inode.i_block[b]);
            for (int j = 0; j < 4; j++) {
                if (fb.b_content[j].b_inodo == -1) continue;
                char nameBuf[13] = {0};
                std::strncpy(nameBuf, fb.b_content[j].b_name, 12);
                std::string name(nameBuf);
                if (name == "." || name == "..") continue;
                dot << "  inode" << i << " -> inode" << fb.b_content[j].b_inodo
                    << " [label=\"" << name << "\"]\n";
            }
        }
    }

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
    return "REP INODE: reporte generado en " + outPath;
}
