#include "../../include/reports/BlockReport.h"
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

std::string reportBlock(const std::string& diskPath, const std::string& outPath,
                        const std::string& partId) {
    auto file = Utilities::OpenFile(diskPath);
    if (!file.is_open()) return "Error: no se pudo abrir " + diskPath;

    MBR mbr{}; file.seekg(0); file.read(reinterpret_cast<char*>(&mbr), sizeof(MBR));
    int32_t partStart = findPartStart(mbr, partId);
    if (partStart == -1) { file.close(); return "Error: no hay particion montada con ID " + partId; }

    SuperBlock sb = Ext2Helper::readSuperBlock(file, partStart);

    // Determinar tipo de cada bloque usando arreglo estatico (sin vector)
    static const int MAX_BLOCKS = 4096;
    char blockType[MAX_BLOCKS];
    for (int i = 0; i < MAX_BLOCKS; i++) blockType[i] = 0;

    int32_t bcount = (sb.s_blocks_count < MAX_BLOCKS) ? sb.s_blocks_count : MAX_BLOCKS;

    for (int32_t i = 0; i < sb.s_inodes_count; i++) {
        char bit;
        file.seekg(sb.s_bm_inode_start + i);
        file.read(&bit, 1);
        if (bit != '1') continue;
        Inode inode = Ext2Helper::readInode(file, sb, i);
        for (int b = 0; b < 12; b++) {
            if (inode.i_block[b] == -1) continue;
            int32_t bIdx = inode.i_block[b];
            if (bIdx >= 0 && bIdx < bcount)
                blockType[bIdx] = inode.i_type;
        }
    }

    std::ostringstream dot;
    dot << "digraph BLOCKS {\n";
    dot << "  node [shape=none margin=0]\n";
    dot << "  rankdir=LR\n";
    dot << "  edge [fontsize=10]\n";

    int reported = 0;
    for (int32_t i = 0; i < bcount; i++) {
        char bit;
        file.seekg(sb.s_bm_block_start + i);
        file.read(&bit, 1);
        if (bit != '1') continue;

        dot << "  block" << i << " [label=<\n";
        dot << "    <TABLE BORDER=\"1\" CELLBORDER=\"1\" CELLSPACING=\"0\">\n";

        if (blockType[i] == '0') {
            FolderBlock fb = Ext2Helper::readFolderBlock(file, sb, i);
            dot << "      <TR><TD COLSPAN=\"2\" BGCOLOR=\"#313244\">"
                << "<FONT COLOR=\"#89b4fa\"><B>Bloque Carpeta " << i
                << "</B></FONT></TD></TR>\n";
            for (int j = 0; j < 4; j++) {
                char nameBuf[13] = {0};
                std::strncpy(nameBuf, fb.b_content[j].b_name, 12);
                std::string name  = (nameBuf[0] != '\0') ? nameBuf : "-";
                std::string inodo = (fb.b_content[j].b_inodo == -1) ? "-" :
                                     std::to_string(fb.b_content[j].b_inodo);
                dot << "      <TR>"
                    << "<TD BGCOLOR=\"#1e1e2e\"><FONT COLOR=\"#cdd6f4\">" << name << "</FONT></TD>"
                    << "<TD BGCOLOR=\"#1e1e2e\"><FONT COLOR=\"#a6e3a1\">" << inodo << "</FONT></TD>"
                    << "</TR>\n";
            }
        } else if (blockType[i] == '1') {
            FileBlock fb = Ext2Helper::readFileBlock(file, sb, i);
            char content[65] = {0};
            std::memcpy(content, fb.b_content, 64);
            std::string contentStr;
            for (int c = 0; c < 64 && content[c] != '\0'; c++) {
                char ch = content[c];
                if      (ch == '"')  contentStr += "\\\"";
                else if (ch == '<')  contentStr += "&lt;";
                else if (ch == '>')  contentStr += "&gt;";
                else if (ch == '&')  contentStr += "&amp;";
                else if (ch == '\n') contentStr += "\\n";
                else contentStr += ch;
            }
            dot << "      <TR><TD BGCOLOR=\"#313244\">"
                << "<FONT COLOR=\"#fab387\"><B>Bloque Archivo " << i
                << "</B></FONT></TD></TR>\n";
            dot << "      <TR><TD BGCOLOR=\"#1e1e2e\"><FONT COLOR=\"#a6e3a1\">"
                << contentStr << "</FONT></TD></TR>\n";
        }

        dot << "    </TABLE>>]\n";
        reported++;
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
            int32_t parentBlock = inode.i_block[b];
            FolderBlock fb = Ext2Helper::readFolderBlock(file, sb, parentBlock);
            for (int j = 0; j < 4; j++) {
                if (fb.b_content[j].b_inodo == -1) continue;
                char nameBuf[13] = {0};
                std::strncpy(nameBuf, fb.b_content[j].b_name, 12);
                std::string name(nameBuf);
                if (name == "." || name == "..") continue;
                int32_t childInodeIdx = fb.b_content[j].b_inodo;
                Inode childInode = Ext2Helper::readInode(file, sb, childInodeIdx);
                if (childInode.i_block[0] == -1) continue;
                dot << "  block" << parentBlock << " -> block" << childInode.i_block[0]
                    << " [label=\"" << name << "\"]\n";
            }
        }
    }

    dot << "}\n";
    file.close();

    if (reported == 0) return "Error: no hay bloques usados";

    std::filesystem::path out(outPath);
    std::filesystem::create_directories(out.parent_path());
    std::string dotFile = outPath + ".dot";
    std::ofstream dotOut(dotFile);
    if (!dotOut.is_open()) return "Error: no se pudo escribir " + dotFile;
    dotOut << dot.str(); dotOut.close();

    std::string cmd = "dot -Tjpg -o \"" + outPath + "\" \"" + dotFile + "\"";
    if (system(cmd.c_str()) != 0) return "Error: Graphviz fallo";
    return "REP BLOCK: reporte generado en " + outPath;
}
