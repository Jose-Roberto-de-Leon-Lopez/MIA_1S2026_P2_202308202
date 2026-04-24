#include "../../include/reports/LsReport.h"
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

static std::string permToStr(char* perm, char type) {
    char buf[4] = {0};
    std::strncpy(buf, perm, 3);
    std::string result = (type == '0') ? "d" : "-";
    for (int i = 0; i < 3; i++) {
        int p = buf[i] - '0';
        result += (p & 4) ? "r" : "-";
        result += (p & 2) ? "w" : "-";
        result += (p & 1) ? "x" : "-";
    }
    return result;
}

std::string reportLs(const std::string& diskPath, const std::string& outPath,
                     const std::string& dirPath, const std::string& partId) {
    if (dirPath.empty())
        return "Error: REP ls requiere -path_file_ls";

    auto file = Utilities::OpenFile(diskPath);
    if (!file.is_open()) return "Error: no se pudo abrir " + diskPath;

    MBR mbr{}; file.seekg(0); file.read(reinterpret_cast<char*>(&mbr), sizeof(MBR));
    int32_t partStart = findPartStart(mbr, partId);
    if (partStart == -1) { file.close(); return "Error: no hay particion montada con ID " + partId; }

    SuperBlock sb = Ext2Helper::readSuperBlock(file, partStart);

    int32_t dirIdx = Ext2Helper::resolvePath(file, sb, dirPath);
    if (dirIdx == -1) { file.close(); return "Error: directorio no encontrado: " + dirPath; }

    Inode dirInode = Ext2Helper::readInode(file, sb, dirIdx);
    if (dirInode.i_type != '0') { file.close(); return "Error: la ruta no es un directorio"; }

    std::ostringstream dot;
    dot << "digraph LS {\n  node [shape=none margin=0]\n";
    dot << "  ls [label=<\n";
    dot << "    <TABLE BORDER=\"1\" CELLBORDER=\"1\" CELLSPACING=\"0\">\n";
    dot << "      <TR>"
        << "<TD BGCOLOR=\"#313244\"><FONT COLOR=\"#89b4fa\"><B>Permisos</B></FONT></TD>"
        << "<TD BGCOLOR=\"#313244\"><FONT COLOR=\"#89b4fa\"><B>UID</B></FONT></TD>"
        << "<TD BGCOLOR=\"#313244\"><FONT COLOR=\"#89b4fa\"><B>GID</B></FONT></TD>"
        << "<TD BGCOLOR=\"#313244\"><FONT COLOR=\"#89b4fa\"><B>Size</B></FONT></TD>"
        << "<TD BGCOLOR=\"#313244\"><FONT COLOR=\"#89b4fa\"><B>Fecha</B></FONT></TD>"
        << "<TD BGCOLOR=\"#313244\"><FONT COLOR=\"#89b4fa\"><B>Tipo</B></FONT></TD>"
        << "<TD BGCOLOR=\"#313244\"><FONT COLOR=\"#89b4fa\"><B>Nombre</B></FONT></TD>"
        << "</TR>\n";

    for (int b = 0; b < 12; b++) {
        if (dirInode.i_block[b] == -1) continue;
        FolderBlock fb = Ext2Helper::readFolderBlock(file, sb, dirInode.i_block[b]);
        for (int j = 0; j < 4; j++) {
            if (fb.b_content[j].b_inodo == -1) continue;
            char nameBuf[13] = {0};
            std::strncpy(nameBuf, fb.b_content[j].b_name, 12);
            std::string name(nameBuf);
            if (name == "." || name == "..") continue;

            Inode child = Ext2Helper::readInode(file, sb, fb.b_content[j].b_inodo);

            char mtime[32] = {0};
            struct tm* t = localtime(&child.i_mtime);
            strftime(mtime, 32, "%Y-%m-%d", t);

            std::string perms = permToStr(child.i_perm, child.i_type);
            std::string tipo  = (child.i_type == '0') ? "Carpeta" : "Archivo";

            dot << "      <TR>"
                << "<TD BGCOLOR=\"#1e1e2e\"><FONT COLOR=\"#cdd6f4\">" << perms << "</FONT></TD>"
                << "<TD BGCOLOR=\"#1e1e2e\"><FONT COLOR=\"#cdd6f4\">" << child.i_uid << "</FONT></TD>"
                << "<TD BGCOLOR=\"#1e1e2e\"><FONT COLOR=\"#cdd6f4\">" << child.i_gid << "</FONT></TD>"
                << "<TD BGCOLOR=\"#1e1e2e\"><FONT COLOR=\"#cdd6f4\">" << child.i_s << "</FONT></TD>"
                << "<TD BGCOLOR=\"#1e1e2e\"><FONT COLOR=\"#cdd6f4\">" << mtime << "</FONT></TD>"
                << "<TD BGCOLOR=\"#1e1e2e\"><FONT COLOR=\"#" << (child.i_type == '0' ? "89b4fa" : "a6e3a1") << "\">" << tipo << "</FONT></TD>"
                << "<TD BGCOLOR=\"#1e1e2e\"><FONT COLOR=\"#cdd6f4\">" << name << "</FONT></TD>"
                << "</TR>\n";
        }
    }

    dot << "    </TABLE>>]\n}\n";
    file.close();

    std::filesystem::path out(outPath);
    std::filesystem::create_directories(out.parent_path());
    std::string dotFile = outPath + ".dot";
    std::ofstream dotOut(dotFile);
    if (!dotOut.is_open()) return "Error: no se pudo escribir " + dotFile;
    dotOut << dot.str(); dotOut.close();

    std::string cmd = "dot -Tjpg -o \"" + outPath + "\" \"" + dotFile + "\"";
    if (system(cmd.c_str()) != 0) return "Error: Graphviz fallo";
    return "REP LS: reporte generado en " + outPath;
}
