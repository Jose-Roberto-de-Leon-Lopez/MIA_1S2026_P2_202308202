#include "../../include/reports/FileReport.h"
#include "../../include/Structs.h"
#include "../../include/Utilities.h"
#include "../../include/Ext2Helper.h"
#include <cstring>
#include <cctype>
#include <sstream>
#include <fstream>
#include <filesystem>
#include <cstdlib>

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

std::string reportFile(const std::string& diskPath, const std::string& outPath,
                       const std::string& filePath, const std::string& partId) {
    if (filePath.empty())
        return "Error: REP file requiere -path_file_ls";

    auto file = Utilities::OpenFile(diskPath);
    if (!file.is_open()) return "Error: no se pudo abrir " + diskPath;

    MBR mbr{}; file.seekg(0); file.read(reinterpret_cast<char*>(&mbr), sizeof(MBR));
    int32_t partStart = findPartStart(mbr, partId);
    if (partStart == -1) { file.close(); return "Error: no hay particion montada con ID " + partId; }

    SuperBlock sb = Ext2Helper::readSuperBlock(file, partStart);

    int32_t inodeIdx = Ext2Helper::resolvePath(file, sb, filePath);
    if (inodeIdx == -1) { file.close(); return "Error: archivo no encontrado: " + filePath; }

    Inode inode = Ext2Helper::readInode(file, sb, inodeIdx);
    if (inode.i_type != '1') { file.close(); return "Error: la ruta no es un archivo"; }

    std::string content = Ext2Helper::readFileContent(file, sb, inode);
    file.close();

    size_t lastSlash = filePath.rfind('/');
    std::string fileName = filePath.substr(lastSlash + 1);

    std::filesystem::path out(outPath);
    std::filesystem::create_directories(out.parent_path());

    // Respetar la extension indicada en -path; si es imagen, generar dot + graphviz
    std::string ext = out.extension().string();
    // Normalizar a minusculas
    for (char& c : ext) c = (char)std::tolower((unsigned char)c);

    bool isImage = (ext == ".jpg" || ext == ".jpeg" || ext == ".png" || ext == ".pdf");

    if (isImage) {
        // Generar dot y convertir con graphviz
        std::string dotPath = outPath + ".dot";
        std::ofstream dotOut(dotPath);
        if (!dotOut.is_open()) return "Error: no se pudo escribir " + dotPath;
        dotOut << "digraph G {\n";
        dotOut << "  node [shape=plaintext]\n";
        dotOut << "  file [label=<\n";
        dotOut << "    <TABLE BORDER=\"1\" CELLBORDER=\"0\" CELLSPACING=\"0\">\n";
        dotOut << "      <TR><TD BGCOLOR=\"#4CAF50\"><B>" << fileName << "</B></TD></TR>\n";
        std::istringstream ss(content);
        std::string line;
        while (std::getline(ss, line)) {
            // Escapar caracteres especiales de graphviz
            std::string escaped;
            for (char c : line) {
                if (c == '<') escaped += "&lt;";
                else if (c == '>') escaped += "&gt;";
                else if (c == '&') escaped += "&amp;";
                else escaped += c;
            }
            dotOut << "      <TR><TD ALIGN=\"LEFT\">" << escaped << "</TD></TR>\n";
        }
        dotOut << "    </TABLE>>]\n";
        dotOut << "}\n";
        dotOut.close();

        std::string fmt = (ext == ".png") ? "png" : (ext == ".pdf") ? "pdf" : "jpg";
        std::string cmd = "dot -T" + fmt + " \"" + dotPath + "\" -o \"" + outPath + "\"";
        int ret = std::system(cmd.c_str());
        if (ret != 0) return "Error: graphviz fallo al generar " + outPath;
        return "REP FILE: reporte generado en " + outPath;
    }

    // Para .txt u otras extensiones de texto
    std::ofstream txtOut(outPath);
    if (!txtOut.is_open()) return "Error: no se pudo escribir " + outPath;
    txtOut << "=== " << fileName << " ===\n" << content << "\n";
    txtOut.close();

    return "REP FILE: reporte generado en " + outPath;
}