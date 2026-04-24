#include "../../include/reports/SbReport.h"
#include "../../include/Structs.h"
#include "../../include/Utilities.h"
#include "../../include/Ext2Helper.h"
#include <cstring>
#include <ctime>
#include <sstream>
#include <fstream>
#include <filesystem>

// Busca el partStart en el MBR usando el ID de particion.
// Si no lo encuentra por ID, usa la primera particion montada como fallback.
static int32_t findPartStart(const MBR& mbr, const std::string& partId) {
    if (!partId.empty()) {
        for (int i = 0; i < 4; i++) {
            char idBuf[5] = {0};
            std::strncpy(idBuf, mbr.mbr_partitions[i].part_id, 4);
            if (partId == idBuf)
                return mbr.mbr_partitions[i].part_start;
        }
    }
    // Fallback: primera particion montada
    for (int i = 0; i < 4; i++)
        if (mbr.mbr_partitions[i].part_status[0] == '1')
            return mbr.mbr_partitions[i].part_start;
    return -1;
}

std::string reportSb(const std::string& diskPath, const std::string& outPath,
                     const std::string& partId) {
    auto file = Utilities::OpenFile(diskPath);
    if (!file.is_open()) return "Error: no se pudo abrir " + diskPath;

    MBR mbr{}; file.seekg(0); file.read(reinterpret_cast<char*>(&mbr), sizeof(MBR));
    int32_t partStart = findPartStart(mbr, partId);
    if (partStart == -1) { file.close(); return "Error: no hay particion montada con ID " + partId; }

    SuperBlock sb = Ext2Helper::readSuperBlock(file, partStart);
    file.close();

    if (sb.s_magic != 0xEF53)
        return "Error: la particion no esta formateada como EXT2";

    char mtime[32] = {0}, umtime[32] = {0};
    struct tm* t = localtime(&sb.s_mtime);
    strftime(mtime, 32, "%Y-%m-%d %H:%M:%S", t);
    t = localtime(&sb.s_umtime);
    strftime(umtime, 32, "%Y-%m-%d %H:%M:%S", t);

    std::ostringstream dot;
    dot << "digraph SB {\n  node [shape=none margin=0]\n";
    dot << "  sb [label=<\n";
    dot << "    <TABLE BORDER=\"1\" CELLBORDER=\"1\" CELLSPACING=\"0\">\n";
    dot << "      <TR><TD COLSPAN=\"2\" BGCOLOR=\"#313244\"><FONT COLOR=\"#89b4fa\"><B>SuperBlock</B></FONT></TD></TR>\n";

    auto row = [&](const std::string& k, const std::string& v) {
        dot << "      <TR><TD BGCOLOR=\"#1e1e2e\"><FONT COLOR=\"#cdd6f4\">" << k << "</FONT></TD>"
            << "<TD BGCOLOR=\"#1e1e2e\"><FONT COLOR=\"#a6e3a1\">" << v << "</FONT></TD></TR>\n";
    };

    row("filesystem_type",   std::to_string(sb.s_filesystem_type));
    row("inodes_count",      std::to_string(sb.s_inodes_count));
    row("blocks_count",      std::to_string(sb.s_blocks_count));
    row("free_blocks_count", std::to_string(sb.s_free_blocks_count));
    row("free_inodes_count", std::to_string(sb.s_free_inodes_count));
    row("mtime",             mtime);
    row("umtime",            umtime);
    row("mnt_count",         std::to_string(sb.s_mnt_count));
    row("magic",             "0xEF53");
    row("inode_s",           std::to_string(sb.s_inode_s) + " bytes");
    row("block_s",           std::to_string(sb.s_block_s) + " bytes");
    row("firts_ino",         std::to_string(sb.s_firts_ino));
    row("first_blo",         std::to_string(sb.s_first_blo));
    row("bm_inode_start",    std::to_string(sb.s_bm_inode_start));
    row("bm_block_start",    std::to_string(sb.s_bm_block_start));
    row("inode_start",       std::to_string(sb.s_inode_start));
    row("block_start",       std::to_string(sb.s_block_start));

    dot << "    </TABLE>>]\n}\n";

    std::filesystem::path out(outPath);
    std::filesystem::create_directories(out.parent_path());
    std::string dotFile = outPath + ".dot";
    std::ofstream dotOut(dotFile);
    if (!dotOut.is_open()) return "Error: no se pudo escribir " + dotFile;
    dotOut << dot.str(); dotOut.close();

    std::string cmd = "dot -Tjpg -o \"" + outPath + "\" \"" + dotFile + "\"";
    if (system(cmd.c_str()) != 0) return "Error: Graphviz fallo";
    return "REP SB: reporte generado en " + outPath;
}
