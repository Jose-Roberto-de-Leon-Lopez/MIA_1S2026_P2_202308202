#include "../../include/reports/BmInodeReport.h"
#include "../../include/Structs.h"
#include "../../include/Utilities.h"
#include "../../include/Ext2Helper.h"
#include <cstring>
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

std::string reportBmInode(const std::string& diskPath, const std::string& outPath,
                          const std::string& partId) {
    auto file = Utilities::OpenFile(diskPath);
    if (!file.is_open()) return "Error: no se pudo abrir " + diskPath;

    MBR mbr{}; file.seekg(0); file.read(reinterpret_cast<char*>(&mbr), sizeof(MBR));
    int32_t partStart = findPartStart(mbr, partId);
    if (partStart == -1) { file.close(); return "Error: no hay particion montada con ID " + partId; }

    SuperBlock sb = Ext2Helper::readSuperBlock(file, partStart);

    std::filesystem::path out(outPath);
    std::filesystem::create_directories(out.parent_path());

    // bm_inode siempre se genera como .txt
    std::string txtPath = outPath;
    if (txtPath.size() > 4 &&
        txtPath.substr(txtPath.size()-4) == ".jpg")
        txtPath = txtPath.substr(0, txtPath.size()-4) + ".txt";

    std::ofstream txtOut(txtPath);
    if (!txtOut.is_open()) { file.close(); return "Error: no se pudo escribir " + txtPath; }

    int col = 0;
    for (int32_t i = 0; i < sb.s_inodes_count; i++) {
        char bit;
        file.seekg(sb.s_bm_inode_start + i);
        file.read(&bit, 1);
        txtOut << bit;
        col++;
        if (col == 20) { txtOut << "\n"; col = 0; }
        else txtOut << " ";
    }
    if (col > 0) txtOut << "\n";

    txtOut.close();
    file.close();
    return "REP BM_INODE: reporte generado en " + txtPath;
}
