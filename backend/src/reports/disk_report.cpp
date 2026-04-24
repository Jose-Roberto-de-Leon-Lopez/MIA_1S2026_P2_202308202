#include "../../include/reports/DiskReport.h"
#include "../../include/Structs.h"
#include "../../include/Utilities.h"
#include <cstring>
#include <sstream>
#include <fstream>
#include <filesystem>
#include <vector>
#include <algorithm>
#include <iomanip>

std::string reportDisk(const std::string& diskPath, const std::string& outPath) {

    auto file = Utilities::OpenFile(diskPath);
    if (!file.is_open())
        return "Error: no se pudo abrir " + diskPath;

    MBR mbr{};
    file.seekg(0);
    file.read(reinterpret_cast<char*>(&mbr), sizeof(MBR));
    file.close();

    // ---- Construir segmentos del disco -----------------------
    // Cada segmento: {start, size, label, color}
    struct Segment {
        int32_t     start, size;
        std::string label, color;
    };
    std::vector<Segment> segs;

    // MBR siempre ocupa el inicio
    segs.push_back({0, (int32_t)sizeof(MBR), "MBR", "#89b4fa"});

    // Agregar particiones
    for (int i = 0; i < 4; i++) {
        Partition& p = mbr.mbr_partitions[i];
        if (p.part_start == -1) continue;
        std::string pname(p.part_name, strnlen(p.part_name, 16));
        std::string color = (p.part_type[0] == 'E') ? "#fab387" : "#a6e3a1";
        segs.push_back({p.part_start, p.part_s, pname, color});

        // Si es extendida, leer sus EBRs y lógicas
        if (p.part_type[0] == 'E') {
            auto ef = Utilities::OpenFile(diskPath);
            int32_t ebrPos = p.part_start;
            while (ebrPos != -1) {
                EBR ebr{};
                ef.seekg(ebrPos);
                ef.read(reinterpret_cast<char*>(&ebr), sizeof(EBR));

                // EBR mismo
                segs.push_back({ebrPos, (int32_t)sizeof(EBR), "EBR", "#cba6f7"});

                // Lógica (si tiene)
                if (ebr.part_s > 0) {
                    std::string lname(ebr.part_name,
                        strnlen(ebr.part_name, 16));
                    segs.push_back({ebr.part_start, ebr.part_s,
                                    lname + " (L)", "#89dceb"});
                }
                ebrPos = ebr.part_next;
            }
            ef.close();
        }
    }

    // Ordenar por start
    std::sort(segs.begin(), segs.end(),
              [](const Segment& a, const Segment& b){ return a.start < b.start; });

    // Agregar espacios libres
    std::vector<Segment> full;
    int32_t cursor = 0;
    for (auto& s : segs) {
        if (s.start > cursor)
            full.push_back({cursor, s.start - cursor, "Libre", "#45475a"});
        full.push_back(s);
        cursor = s.start + s.size;
    }
    if (cursor < mbr.mbr_tamano)
        full.push_back({cursor, mbr.mbr_tamano - cursor, "Libre", "#45475a"});

    // ---- Generar .dot ----------------------------------------
    std::ostringstream dot;
    dot << "digraph DISK {\n";
    dot << "  rankdir=LR\n";
    dot << "  node [shape=plaintext]\n";
    dot << "  disk [label=<\n";
    dot << "    <TABLE BORDER='0' CELLBORDER='1' CELLSPACING='0'>\n";
    dot << "      <TR>\n";

    for (auto& s : full) {
        double pct = (double)s.size / mbr.mbr_tamano * 100.0;
        std::ostringstream pctStr;
        pctStr << std::fixed << std::setprecision(2) << pct << "%";

        dot << "        <TD BGCOLOR='" << s.color << "' WIDTH='"
            << std::max(1, (int)(pct * 2)) << "'>"
            << "<FONT COLOR='#1e1e2e'><B>" << s.label << "</B><BR/>"
            << pctStr.str() << "</FONT></TD>\n";
    }

    dot << "      </TR>\n";
    dot << "    </TABLE>>]\n}\n";

    // ---- Guardar .dot y generar .jpg -------------------------
    std::filesystem::path out(outPath);
    std::filesystem::create_directories(out.parent_path());

    std::string dotFile = outPath + ".dot";
    std::ofstream dotOut(dotFile);
    if (!dotOut.is_open())
        return "Error: no se pudo escribir " + dotFile;
    dotOut << dot.str();
    dotOut.close();

    std::string cmd = "dot -Tjpg -o \"" + outPath + "\" \"" + dotFile + "\"";
    int ret = system(cmd.c_str());
    if (ret != 0)
        return "Error: Graphviz falló. ¿Está instalado? (sudo apt install graphviz)";

    return "REP DISK: reporte generado en " + outPath;
}
