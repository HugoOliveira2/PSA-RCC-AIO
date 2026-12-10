using System;
using System.IO;
using System.Linq;
using System.Reflection;
using System.Threading;
using System.Windows.Forms;

namespace AioAssist
{
    internal static class AioCrossTests
    {
        private static int count;
        private static void Check(bool value, string message) { if (!value) throw new Exception("FALHOU cruzamento: " + message); count++; }
        private static T Control<T>(object form, string name)
        { return (T)form.GetType().GetField(name, BindingFlags.Instance | BindingFlags.NonPublic).GetValue(form); }
        public static int Run()
        {
            count = 0; var data = AioCrossData.Load();
            var snapshot = OfflineData.Load(Path.Combine(AppDomain.CurrentDomain.BaseDirectory, "..", "examples", "leitura-anonimizada.json"));
            string original = snapshot.Data["B1"]; byte[] bytes = AioMap.Bytes(original);
            var primary = data.Entries.Where(e => !e.Field.Alternative).ToList();
            var alternative = data.Entries.Where(e => e.Field.Alternative).ToList();
            Check(data.Entries.Count == 312 && primary.Count == 292 && alternative.Count == 20, "292 principais e20 alternativos sem promover bits reservados");
            Check(primary.Count(e => e.Kind == "exact") == 258, "258 nomes exatos originais preservados");
            Check(primary.Count(e => e.Kind == "position") == 29, "29 candidatos posicionais originais preservados");
            Check(primary.Count(e => e.Kind == "none") == 5, "5 campos originais sem correspondente");
            Check(primary.Count(e => e.MissingDescription) == 188, "188 campos originais sem descricao AIO");
            Check(primary.Count(e => e.MissingDescription && e.Candidates.Any(c => c.Legacy.Length > 0)) == 166, "166 descricoes originais encontradas no nac.json");
            Check(alternative.Count(e => e.Kind == "exact") == 18 && alternative.Count(e => e.Kind == "position") == 2, "18 novos nomes exatos e2 candidatos posicionais");
            Check(data.Summary().Contains("312 campos") && data.Summary().Contains("276 vínculos por nome") && data.Summary().Contains("31 por posição"), "resumo usa totais do novo catalogo");
            Check(alternative.Select(e => e.Field.Name).OrderBy(n => n).SequenceEqual(data.Map.AlternativeFields.Select(f => f.Name).OrderBy(n => n)), "todos os alternativos presentes uma unica vez");
            var ods = alternative.Single(e => e.Field.Name == "ODS_TYPE_000");
            Check(ods.Kind == "exact" && ods.Candidates.Single().Zone == "2108" && ods.Candidates[0].Bits == "9.4-9.3" && ods.Candidates[0].Delta == 536, "ODS preserva zona e layout NAC independentes do endereco B1");
            Check(ods.Candidates[0].SameWidth && ods.Candidates[0].ByteAligned, "ODS tem mesma largura e deslocamento de bytes inteiro");
            var odsChoices = OfflineData.Object(ods.Candidates[0].Legacy.Single(l => OfflineData.StringValue(l, "name") == "ODS_TYPE")["choices"]);
            Check(Convert.ToString(odsChoices["0"]) == "Rear" && Convert.ToString(odsChoices["1"]) == "Front / Rear" && Convert.ToString(odsChoices["2"]) == "Front + Side / Rear + Side", "mascara18 normalizada para codigos0,1,2 sem confundir com08,10");
            Check(!odsChoices.ContainsKey("3"), "codigo3 nao recebe significado inventado");
            Check(ods.Field.Choices.Count == 0, "referencias NAC nao alteram o mapa de gravacao AIO");
            var obstacle = alternative.Single(e => e.Field.Name == "OBSTACLE_DETECTION");
            Check(obstacle.Kind == "exact" && obstacle.Candidates.Single().Zone == "210C" && obstacle.Candidates[0].Bits == "2.4", "OBSTACLE usa a zona do candidato NAC correto");
            var mirror = alternative.Single(e => e.Field.Name == "MIRRORLINK_FUNCTION");
            Check(mirror.Kind == "position" && mirror.Candidates.Single().Name == "DISPLAYING_MIRRORLINK_TOUCH_BUTTON", "MirrorLink permanece candidato posicional de nome diferente");
            var traffic = alternative.Single(e => e.Field.Name == "TRAFFIC_DATA_DISPLAY");
            Check(traffic.Kind == "position" && traffic.Candidates.Single().Name == "EXPORT_INFO_TRAFFIC_000", "trafego permanece candidato posicional");
            Check(data.Entries.Count(e => e.HasVehicleTest) == 1 && ods.TestedValue == 1 && ods.TestDate == "2026-12-04" && ods.TestScope.Contains("PARKING_ASSISTANCE=1"), "teste do usuario limitado ao ODS1 e ao conjunto informado");
            var odsPayload = (byte[])bytes.Clone(); ods.Field.Put(odsPayload, 0);
            Check(data.Hypothesis(ods, odsPayload) == "Hipótese NAC: Traseiro", "referencia de ODS0 mostrada sem afirmar teste fisico");
            Check(data.VehicleTest(ods, odsPayload).Contains("difere do código 1 testado"), "leitura antiga0 nao apresentada como codigo confirmado");
            ods.Field.Put(odsPayload, 1);
            Check(data.Hypothesis(ods, odsPayload) == "Hipótese NAC: Dianteiro / traseiro", "referencia de ODS1 correta");
            Check(data.VehicleTest(ods, odsPayload).Contains("mesmo código testado") && data.VehicleTest(ods, odsPayload).Contains("não valida os demais códigos"), "relato confirmado com escopo sem generalizar");
            ods.Field.Put(odsPayload, 2);
            Check(data.Hypothesis(ods, odsPayload).Contains("com laterais") && data.VehicleTest(ods, odsPayload).Contains("difere do código 1 testado"), "ODS2 continua somente referencia NAC");
            ods.Field.Put(odsPayload, 3);
            Check(data.Hypothesis(ods, odsPayload).Contains("Sem rótulo NAC") && data.VehicleTest(ods, odsPayload).Contains("difere do código 1 testado"), "ODS3 continua sem rotulo nem confirmacao");
            Check(data.VehicleTest(obstacle, bytes).Contains("Sem teste no veículo"), "outros campos nao recebem confirmacao herdada do ODS");
            var theme = data.Entries.Single(e => e.Field.Name == "AMBIANCE_DEFAULT_000");
            Check(theme.Kind == "exact" && theme.Candidates[0].Zone == "2127" && theme.Candidates[0].Bits == "4.7-4.5" && theme.Candidates[0].Delta == 72, "tema conserva bits com deslocamento de 9 bytes");
            Check(data.AioValue(theme, bytes).StartsWith("2 — Código de tema 2"), "valor AIO original preservado");
            Check(!data.Entries.Any(e => e.Field.Name == "AMBIANCE_CURRENT_000"), "campo reservado nao promovido a parametro");
            var climate = data.Entries.Single(e => e.Field.Name == "TYPE_AIR_CONDITIONING");
            Check(climate.Kind == "position" && climate.Candidates[0].Zone == "210D", "alias climatico explicitamente posicional");
            Check(data.Hypothesis(climate, bytes).StartsWith("Hipótese NAC:"), "rotulo transferido marcado como hipotese");
            Check(data.AioValue(climate, bytes).Contains("Ar-condicionado simples"), "interpretacao AIO nao substituida pela NAC");
            var dsp = data.Entries.Single(e => e.Field.Name == "TYPE_EXP_MEDIA_CAN_000").Candidates[0];
            Check(dsp.Legacy.Any(d => OfflineData.Object(d["choices"]).ContainsKey("2")), "valor 0x10 normalizado para codigo 2 sob mascara 0x18");
            var width = data.Entries.Single(e => e.Field.Name == "CPAS_PUSH_POS_000");
            Check(!width.Candidates[0].SameWidth && data.Hypothesis(width, bytes).Contains("largura diferente"), "largura divergente bloqueia interpretacao do valor");
            var conflict = data.Entries.Single(e => e.Field.Name == "NAME_ITEM4_FAMILY_1_001");
            Check(conflict.LinkLabel == "Descrição NAC ambígua" && data.Hypothesis(conflict, bytes).Contains("divergentes"), "erro de indice no NAC nao encoberto");
            var missing = data.Entries.Single(e => e.Field.Name == "PRESENCE_BLUETOOTH_FUNCTION");
            Check(missing.Kind == "none" && missing.Candidates.Count == 0, "nao inventa vinculo Bluetooth");
            Check(AioCrossData.TranslateDescription("Vehicule menu 2 Item 7") == "Menu do veículo 2, item 7", "descricao de menu traduzida");
            foreach (var entry in data.Entries)
            {
                Check(data.AioValue(entry, bytes).Length > 0 && data.Description(entry).Length > 0, "campo consultavel " + entry.Field.Name);
                data.Hypothesis(entry, bytes);
            }
            Check(AioMap.Hex(bytes) == original && snapshot.Data["B1"] == original, "nenhum byte AIO alterado pela consulta");
            Exception failure = null;
            var thread = new Thread(delegate()
            {
                try
                {
                    using (var form = new AioCrossView(snapshot))
                    {
                        form.ShowInTaskbar = false; form.Opacity = 0; form.Show(); Application.DoEvents();
                        var grid = Control<DataGridView>(form, "grid");
                        form.ShowAll(); Check(grid.Rows.Count == 312, "Todos mostra os312 campos no cruzamento");
                        form.ShowAlternatives(); Check(grid.Rows.Count == 20 && grid.ReadOnly, "filtro mostra20 alternativos em consulta");
                        Check(grid.Rows.Cast<DataGridViewRow>().All(r => Convert.ToString(r.Cells[6].Value) == "Alternativo B1"), "origem alternativa identificada na grade");
                        var row = grid.Rows.Cast<DataGridViewRow>().Single(r => ((AioCrossEntry)r.Tag).Field.Name == "ODS_TYPE_000");
                        grid.CurrentCell = row.Cells[0];
                        string detail = Control<TextBox>(form, "detail").Text;
                        Check(Convert.ToString(row.Cells[0].Value) == "ODS_TYPE_000" && detail.Contains("NAC: 2108") && detail.Contains("código 1 testado"), "identificador original e detalhes acompanham selecao ODS");
                        Check(detail.Contains("1 = Dianteiro / traseiro") && detail.Contains("relatado pelo usuário"), "opcoes normalizadas e origem do teste visiveis");
                        form.SetSearch("MIRRORLINK_FUNCTION");
                        Check(grid.Rows.Count == 1 && Control<TextBox>(form, "detail").Text.Contains("Candidato por posição"), "busca e detalhes de candidato sem equivalencia forçada");
                        form.ShowVehicleTests();
                        Check(grid.Rows.Count == 1 && ((AioCrossEntry)grid.Rows[0].Tag).Field.Name == "ODS_TYPE_000", "filtro de testes mostra somente o relato informado");
                    }
                }
                catch (Exception ex) { failure = ex; }
            });
            thread.SetApartmentState(ApartmentState.STA); thread.Start(); thread.Join();
            if (failure != null) throw new Exception("Interface do cruzamento falhou", failure);
            return count;
        }
    }
}
