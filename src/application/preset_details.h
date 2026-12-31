// what the presets page says about each one
#pragma once
#include "../core/library.h"
#include "simple_mode.h"
#include <string>

namespace afino {

struct PresetDetails { std::string origin, about; };

inline PresetDetails presetDetails(const Preset& p) {
    static const struct { const char* name; const char* origin; const char* about; } known[] = {
        {"Grave de referência", "Pesquisa da Harman, 2018", "Para fones de som neutro. Sobe 6 dB abaixo de 105 Hz, o tanto de grave que a maioria dos ouvintes preferiu nos testes."},
        {"Grave contido", "Olive, 2022", "Como o Grave de referência, com 2 dB a menos. Na pesquisa, 21% das pessoas preferiram assim."},
        {"Grave reforçado", "Olive, 2022", "Como o Grave de referência, com 4 dB a mais. Na pesquisa, 15% das pessoas preferiram de 4 a 6 dB a mais."},
        {"Sala de referência", "Olive e outros, 2013", "Para caixas neutras numa sala comum. Sobe o grave e suaviza um pouco o agudo."},
        {"Sala hi-fi 1974", "Brüel & Kjær, 1974", "Para caixas. O som fica cada vez mais suave do médio para o agudo."},
        {"Cinema (curva X)", "Norma SMPTE ST 202", "Para conferir mixagens de cinema. Corta o agudo como numa sala de exibição."},
        {"Volume baixo", "Norma ISO 226, de 2003", "Para ouvir baixo. Compensa o grave e o agudo que o ouvido perde quando o volume diminui."},
        {"Voz clara", "Estudos de clareza da fala", "Para aulas, chamadas e podcasts. Tira o ronco grave e realça a região que mais ajuda a entender a fala."},
    };
    switch (p.kind) {
        case PresetKind::Flat: return {"Sem ajuste", "O som original, sem nenhum filtro."};
        case PresetKind::Own: return {"Seu", "Um preset que você criou ou importou."};
        case PresetKind::Traditional: return {"Projeto Android", "Um dos presets tradicionais de equalizador. Os ganhos vêm do Android Open Source Project, e a largura dos filtros é nossa."};
        default: break;
    }
    for (const auto& k : known) if (p.name == k.name) return {k.origin, k.about};
    std::string about = p.use + ".";
    if (about[0] >= 'a' && about[0] <= 'z') about[0] -= 'a' - 'A';
    return {"Afino", about};
}

inline std::string filtersText(const Preset& p) {
    if (p.bands.empty()) return "Nenhum filtro";
    return (p.bands.size() == 1 ? "1 filtro" : std::to_string(p.bands.size()) + " filtros") + ", pré-ganho de " + decibels(build(p.bands, {}).preDb);
}

}  // namespace afino
