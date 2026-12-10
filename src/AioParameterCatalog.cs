using System;
using System.Collections.Generic;
using System.Globalization;
using System.Linq;

namespace AioAssist
{
    internal static class AioParameterCatalog
    {
        // Presentation only: identifiers, positions and values remain in aio-b1.json.
        private static readonly Dictionary<string, string> AirConditioning = new Dictionary<string, string>(StringComparer.Ordinal)
        {
            { "AIR_CONDITIONING_FUNCTION", "Função do ar-condicionado" },
            { "TYPE_AIR_CONDITIONING_MIXING", "Mistura de ar: monozona / bizona" },
            { "PRESENCE_PASSENGER_COMPARTMENT_AMBIENT_AIR", "Sistema de medição do ar da cabine" },
            { "REAR_AIR_CONDITIONING_CONTROL_PANEL", "Painel de climatização traseira" },
            { "PRESENCE_PASSENGER_COMPARTMENT_AIR_RECIRCULATION", "Botão de recirculação de ar" },
            { "TYPE_AIR_CONDITIONING_REGULATION", "Tipo de regulagem do ar-condicionado" },
            { "TYPE_AIR_DISTRIBUTION", "Distribuição de ar: monozona / bizona" },
            { "TYPE_AIR_CONDITIONING", "Tipo de ar-condicionado" },
            { "PRESENCE_AIR_CONDITIONING_TEMPERATURE_INCREASE", "Botão AC MAX" },
            { "ENERGY_SAVING_TOUCH_BUTTON", "Botão de economia de energia" },
            { "TOUCH_BUTTON_AIR_BLOWER_CONTROL", "Controle manual do ventilador (botão touch)" },
            { "AIR_BLOWER_CONTROL_INCREASE_TOUCH_BUTTON", "Botão de aumento da ventilação" },
            { "AIR_DISTRIBUTION", "Botão de distribuição de ar" },
            { "TEMPERATURE_CHECK", "Controle de temperatura" },
            { "AUTOMATIC_AIR_CONDITIONING_BUTTON", "Botão AUTO do ar-condicionado" },
            { "PRECOND_PUSH_POS_000", "Posição do botão de pré-condicionamento" },
            { "PRESENCE_PRECONDITIONING_MENU", "Menu de pré-condicionamento" },
            { "PRESENCE_TEMPERATURE_PRECONDITIONING_REQUEST", "Botão de solicitação de pré-condicionamento" },
            { "PRECOND_PUSH_PANEL_000", "Comando de pré-condicionamento no painel" },
            { "AIR_CONDITIONING_RECALL_INFO_000", "Informações de climatização" },
            { "AIR_CONDITIONING_MONO_000", "Modo MONO do ar-condicionado" },
            { "PRESENCE_AIR_CONDITIONING_OFF_TOUCH_BUTTON", "Botão OFF do ar-condicionado" },
            { "AIR_CONDITIONING_IONISOR_CFGS_000", "Ionizador do habitáculo" },
            { "FRAGRANCE_CFG_000", "Perfume do habitáculo" },
            { "AIR_CONDITIONING_STATUSLINE_000", "Barra de estado da climatização" }
        };

        internal static bool IsAirConditioning(AioField field) { return AirConditioning.ContainsKey(field.Name); }
        internal static string DisplayName(AioField field)
        { return field.Name + (field.Alternative ? " [alternativo]" : ""); }
        private static string SearchText(AioField field)
        { string alias; return field.Name + " " + field.Description + " " + (AirConditioning.TryGetValue(field.Name, out alias) ? alias : ""); }
        internal static IEnumerable<AioField> Filter(IEnumerable<AioField> fields, int category, string query)
        { return Filter(fields, category == 1, query).Where(f => category != 2 || f.Alternative); }
        internal static IEnumerable<AioField> Filter(IEnumerable<AioField> fields, bool climateOnly, string query)
        {
            return fields.Where(f => !climateOnly || IsAirConditioning(f)).Where(f =>
                CultureInfo.GetCultureInfo("pt-BR").CompareInfo.IndexOf(
                    SearchText(f), query ?? "",
                    CompareOptions.IgnoreCase | CompareOptions.IgnoreNonSpace) >= 0);
        }
        internal static string Note(AioField field)
        {
            if (field.Alternative)
                return "INTERPRETAÇÃO ALTERNATIVA — edição experimental. Aplicabilidade e efeito nesta AIO ainda não validados. " +
                    (field.Choices.Count == 0 ? "Valores brutos de 0 a " + field.Max + "; o significado dos códigos não está documentado. " : "Rótulos conforme a fonte alternativa; códigos sem rótulo são valores brutos não documentados. ") +
                    "Bytes começam em 1. A revisão mostra outras leituras que mudam nos mesmos bits.";
            if (field.Name == "PRESENCE_AIR_CONDITIONING_TEMPERATURE_INCREASE")
                return "Confirmado na sua AIO: este campo habilita o botão AC MAX. A descrição original acima foi mantida como referência do mapa.";
            if (field.Name == "TOUCH_BUTTON_AIR_BLOWER_CONTROL")
                return "Confirmado na sua AIO: habilitar este campo recuperou o acesso ao controle manual da velocidade do ventilador.";
            return "";
        }
    }
}
