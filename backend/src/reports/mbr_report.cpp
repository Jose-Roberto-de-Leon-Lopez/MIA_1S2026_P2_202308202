#include "../../include/reports/MbrReport.h"
#include "../../include/Structs.h"
#include "../../include/Utilities.h"
#include <cstring>
#include <ctime>
#include <sstream>
#include <fstream>
#include <filesystem>

static std::string charToStr(char c) {
    if (c == '\0' || !isprint((unsigned char)c)) return "N/A";
    return std::string(1, c);
}

std::string reportMbr(const std::string& diskPath, const std::string& outPath) {

    auto file = Utilities::OpenFile(diskPath);
    if (!file.is_open()) return "Error: no se pudo abrir " + diskPath;

    MBR mbr{};
    file.seekg(0);
    file.read(reinterpret_cast<char*>(&mbr), sizeof(MBR));

    char dateStr[32] = {0};
    struct tm* tm_info = localtime(&mbr.mbr_fecha_creacion);
    strftime(dateStr, sizeof(dateStr), "%Y-%m-%d %H:%M:%S", tm_info);

    std::ostringstream dot;
    dot << "digraph MBR {\n";
    dot << "  node [shape=none margin=0]\n";
    dot << "  rankdir=TB\n";

    // ---- Nodo MBR principal ----
    dot << "  mbr [label=<\n";
    dot << "    <TABLE BORDER=\"1\" CELLBORDER=\"1\" CELLSPACING=\"0\">\n";
    dot << "      <TR><TD COLSPAN=\"2\" BGCOLOR=\"#313244\">"
        << "<FONT COLOR=\"#89b4fa\"><B>MBR</B></FONT></TD></TR>\n";

    auto row = [&](const std::string& k, const std::string& v) {
        dot << "      <TR>"
            << "<TD BGCOLOR=\"#1e1e2e\"><FONT COLOR=\"#cdd6f4\">" << k << "</FONT></TD>"
            << "<TD BGCOLOR=\"#1e1e2e\"><FONT COLOR=\"#a6e3a1\">" << v << "</FONT></TD>"
            << "</TR>\n";
    };

    row("Tamano",        std::to_string(mbr.mbr_tamano) + " bytes");
    row("Fecha Creacion", dateStr);
    row("Firma",         std::to_string(mbr.mbr_dsk_signature));
    row("Fit",           charToStr(mbr.dsk_fit[0]));

    // Particiones en el MBR
    for (int i = 0; i < 4; i++) {
        Partition& p = mbr.mbr_partitions[i];
        if (p.part_start == -1) continue;

        char nameBuf[17] = {0}; std::strncpy(nameBuf, p.part_name, 16);
        char idBuf[5]    = {0}; std::strncpy(idBuf,   p.part_id,   4);

        std::string tipo   = "Primaria";
        if (p.part_type[0] == 'E') tipo = "Extendida";
        else if (p.part_type[0] == 'L') tipo = "Logica";
        std::string status = (p.part_status[0] == '1') ? "Montada" : "No montada";
        std::string id     = (idBuf[0] != '\0') ? std::string(idBuf) : "N/A";

        dot << "      <TR><TD COLSPAN=\"2\" BGCOLOR=\"#313244\">"
            << "<FONT COLOR=\"#fab387\"><B>Particion " << (i+1)
            << " - " << nameBuf << "</B></FONT></TD></TR>\n";
        row("Tipo",         tipo);
        row("Fit",          charToStr(p.part_fit[0]));
        row("Inicio (byte)",std::to_string(p.part_start));
        row("Tamano",       std::to_string(p.part_s) + " bytes");
        row("Status",       status);
        row("ID",           id);
    }

    dot << "    </TABLE>>]\n";

    // ---- EBRs si hay partición extendida ----
    for (int i = 0; i < 4; i++) {
        if (mbr.mbr_partitions[i].part_start == -1) continue;
        if (mbr.mbr_partitions[i].part_type[0] != 'E') continue;

        int32_t extStart = mbr.mbr_partitions[i].part_start;
        int32_t ebrPos   = extStart;
        int     ebrCount = 0;
        std::string prevNode = "mbr";

        while (ebrPos != -1) {
            EBR ebr{};
            file.seekg(ebrPos);
            file.read(reinterpret_cast<char*>(&ebr), sizeof(EBR));

            char nameBuf[17] = {0};
            std::strncpy(nameBuf, ebr.part_name, 16);
            std::string ebrName = (nameBuf[0] != '\0') ? nameBuf : "vacio";
            std::string nodeId  = "ebr" + std::to_string(ebrCount);

            dot << "  " << nodeId << " [label=<\n";
            dot << "    <TABLE BORDER=\"1\" CELLBORDER=\"1\" CELLSPACING=\"0\">\n";
            dot << "      <TR><TD COLSPAN=\"2\" BGCOLOR=\"#313244\">"
                << "<FONT COLOR=\"#cba6f7\"><B>EBR " << ebrCount
                << " - " << ebrName << "</B></FONT></TD></TR>\n";

            auto erow = [&](const std::string& k, const std::string& v) {
                dot << "      <TR>"
                    << "<TD BGCOLOR=\"#1e1e2e\"><FONT COLOR=\"#cdd6f4\">" << k << "</FONT></TD>"
                    << "<TD BGCOLOR=\"#1e1e2e\"><FONT COLOR=\"#a6e3a1\">" << v << "</FONT></TD>"
                    << "</TR>\n";
            };

            erow("Fit",          charToStr(ebr.part_fit[0]));
            erow("Inicio",       std::to_string(ebr.part_start));
            erow("Tamano",       std::to_string(ebr.part_s) + " bytes");
            erow("Siguiente",    (ebr.part_next == -1) ? "N/A" : std::to_string(ebr.part_next));

            dot << "    </TABLE>>]\n";

            // Conectar con el nodo anterior
            dot << "  " << prevNode << " -> " << nodeId << "\n";
            prevNode = nodeId;

            if (ebr.part_next == -1 || ebr.part_s == 0) break;
            ebrPos = ebr.part_next;
            ebrCount++;
            if (ebrCount > 50) break; // seguridad
        }
        break; // solo una extendida por disco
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
    if (system(cmd.c_str()) != 0) return "Error: Graphviz fallo al generar el reporte MBR";
    return "REP MBR: reporte generado en " + outPath;
}