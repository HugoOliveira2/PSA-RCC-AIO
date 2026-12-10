using System;
using System.Collections.Generic;
using System.IO;
using System.Linq;
using System.Reflection;
using System.Threading;
using System.Threading.Tasks;
using System.Windows.Forms;

namespace AioAssist
{
    internal static class AioAlternativeTests
    {
        private static int count;
        private static void Check(bool condition, string name)
        { if (!condition) throw new Exception("Alternativos B1: " + name); ++count; }
        private static void Reject(Action action, string name)
        { bool rejected = false; try { action(); } catch (InvalidOperationException) { rejected = true; } Check(rejected, name); }
        private static T Control<T>(object form, string name)
        { return (T)form.GetType().GetField(name, BindingFlags.Instance | BindingFlags.NonPublic).GetValue(form); }

        public static async Task<int> Run()
        {
            count = 0;
            var map = AioMap.Load();
            Check(map.Fields.Count == 292 && map.AlternativeFields.Count == 20 && map.AllFields.Count() == 312, "principal e alternativos completos e separados");
            Check(map.AlternativeFields.All(f => f.Alternative && f.Editable), "vinte campos alternativos editaveis");
            Check(map.AllFields.Select(f => f.Name).Distinct().Count() == 312, "identificadores sem duplicatas");
            Check(AioParameterCatalog.Filter(map.AllFields, 2, "").Count() == 20, "categoria alternativa completa");
            Check(AioParameterCatalog.Filter(map.AllFields, 0, "").Count() == 312, "Todos inclui os alternativos");
            Check(AioParameterCatalog.Filter(map.AllFields, 1, "").Count() == 25, "categoria AC preservada");
            var ods = map.AlternativeFields.Single(f => f.Name == "ODS_TYPE_000");
            var obstacle = map.AlternativeFields.Single(f => f.Name == "OBSTACLE_DETECTION");
            var screen = map.AlternativeFields.Single(f => f.Name == "TYPE_MULTIFUNCTION_TOUCH_SCREEN");
            Check(ods.Bits == "76.4-76.3" && ods.Max == 3 && ods.Choices.Count == 0, "tipo ODS bruto de dois bits sem rotulos inventados");
            Check(obstacle.Bits == "81.4" && obstacle.Max == 1 && obstacle.Choices.Count == 2, "deteccao de obstaculos no bit original");
            Check(AioParameterCatalog.Note(ods).Contains("não validados") && AioParameterCatalog.Note(ods).Contains("0 a 3"), "limites e aplicabilidade informados");
            var baseline = Enumerable.Repeat((byte)0xA5, 180).ToArray();
            var changed = map.Apply(baseline, new Dictionary<string, ulong> { { ods.Name, 2 } });
            Check(changed[75] == 0xB5 && changed.Where((b, i) => b != baseline[i]).Count() == 1, "ODS altera apenas os dois bits do byte76");
            Check(baseline[75] == 0xA5, "preparacao preserva a base original");
            changed = map.Apply(baseline, new Dictionary<string, ulong> { { obstacle.Name, 1 } });
            Check(changed[80] == 0xB5 && changed.Where((b, i) => b != baseline[i]).Count() == 1, "OBSTACLE altera apenas o bit4 do byte81");
            Reject(() => map.Apply(baseline, new Dictionary<string, ulong> { { ods.Name, 4 } }), "ODS fora de 0..3 rejeitado");
            Reject(() => map.Apply(baseline, new Dictionary<string, ulong> { { obstacle.Name, 2 } }), "booleano fora de 0..1 rejeitado");
            Check(!screen.Choices.ContainsKey(0) && screen.Max == 15, "codigo zero de tela nao recebe significado inventado");
            changed = map.Apply(baseline, new Dictionary<string, ulong> { { screen.Name, 0 } });
            Check(screen.Read(changed) == 0 && changed.Where((b, i) => b != baseline[i]).Count() == 1 && ((changed[82] ^ baseline[82]) & ~0x78) == 0,
                "codigo alternativo sem rotulo permite retorno ao backup preservando bits vizinhos");
            Reject(() => map.Apply(baseline, new Dictionary<string, ulong> { { screen.Name, 16 } }), "enum alternativo fora da largura rejeitado");

            // Exercise overlapping interpretations even if future catalogs add aliases.
            var alias = new AioField { Name = "TEST_ALIAS", Bits = "76.3", Start = ods.Start + 1, Width = 1, Type = "bool", Alternative = true, Editable = true };
            map.AlternativeFields.Add(alias);
            var zeros = new byte[180];
            Reject(() => map.Apply(zeros, new Dictionary<string, ulong> { { ods.Name, 2 }, { alias.Name, 1 } }), "sobreposicao contraditoria rejeitada");
            Reject(() => map.Apply(zeros, new Dictionary<string, ulong> { { alias.Name, 1 }, { ods.Name, 2 } }), "conflito rejeitado na ordem inversa");
            Reject(() => map.Apply(zeros, new Dictionary<string, ulong> { { ods.Name, 0 }, { alias.Name, 1 } }), "conflito detectado inclusive em pedido igual a base");
            changed = map.Apply(zeros, new Dictionary<string, ulong> { { ods.Name, 3 }, { alias.Name, 1 } });
            Check(ods.Read(changed) == 3 && alias.Read(changed) == 1, "sobreposicao consistente permitida");
            string review = map.Review(AioMap.Hex(zeros), AioMap.Hex(changed), new Dictionary<string, ulong> { { ods.Name, 3 } });
            Check(review.Contains("TEST_ALIAS") && review.Contains("ALTERNATIVO") && review.Contains("Byte 76"), "revisao inclui origem, bytes e outras leituras afetadas");
            map.AlternativeFields.Remove(alias);

            var snapshot = OfflineData.Load(Path.Combine(AppDomain.CurrentDomain.BaseDirectory, "..", "examples", "leitura-anonimizada.json"));
            string original = snapshot.Data["B1"];
            var edits = new Dictionary<string, ulong> { { ods.Name, (ods.Read(AioMap.Bytes(original)) + 1) % 4 }, { screen.Name, screen.Choices.Keys.Min() } };
            var plan = new AioWritePlan { Fe = snapshot.Data["FE"], Vin = snapshot.Data["B0"], Original = original,
                Changes = edits, Proposed = AioMap.Hex(map.Apply(AioMap.Bytes(original), edits)) };
            plan.Validate(map);
            string folder = Path.Combine(Path.GetTempPath(), "aio-alternatives-" + Guid.NewGuid().ToString("N"));
            Directory.CreateDirectory(folder);
            try
            {
                var wire = new FakeTransport();
                wire.Add("V", "2.0"); wire.Add(">764:664", "OK"); wire.Add(":D91C:83:C0", "50C0", "6783AABBCCDD", "6784"); wire.Add("KK", "OK");
                wire.Add("21FE", "61FE" + plan.Fe); wire.Add("21B0", "61B0" + plan.Vin); wire.Add("21B1", "61B1" + original);
                wire.Add("3BB1" + plan.Proposed, "7F3B78", "7BB1"); wire.Add("21B1", "61B1" + plan.Proposed);
                var session = new Session(wire, s => { }, 90); await session.StartAsync(CancellationToken.None);
                string backup = Path.Combine(folder, "original.json");
                await session.WriteB1Async(map, plan, backup, CancellationToken.None);
                Check(wire.Script.Count == 0 && wire.Sent.Count(s => s.StartsWith("3B")) == 1, "alternativo usa uma gravacao B1 e releitura reais no transporte simulado");
                Check(OfflineData.Load(backup).Data["B1"] == original, "backup original preservado para reversao");
                Check(File.ReadAllText(backup).Contains("alternativeParameters") && File.ReadAllText(backup).Contains(ods.Name), "backup identifica os campos alternativos preparados");
                Check(File.ReadAllText(backup + ".result.json").Contains("\"verified\":true"), "releitura alternativa conferida");
                var restored = new Dictionary<string, ulong>();
                var current = AioMap.Bytes(plan.Proposed); var source = AioMap.Bytes(original);
                foreach (var field in map.AllFields.Where(f => f.Editable))
                    if (field.Read(source) != field.Read(current)) restored.Add(field.Name, field.Read(source));
                Check(AioMap.Hex(map.Apply(current, restored)) == original, "importacao do backup restaura tambem os campos alternativos");
            }
            finally
            {
                string tempRoot = Path.GetFullPath(Path.GetTempPath());
                if (Path.GetFullPath(folder).StartsWith(tempRoot, StringComparison.OrdinalIgnoreCase)) Directory.Delete(folder, true);
            }
            var model = new AioOfflineModel(); model.SetCurrent(snapshot);
            Check(model.Rows.Count == 312 && model.Rows.Count(r => r.Category == "Alternativos B1") == 20, "consulta offline inclui categoria alternativa");
            Check(model.Rows.Single(r => r.Field.Name == ods.Name).Meaning.Contains("não documentado"), "consulta nao inventa significado ODS");
            Check(model.Csv(model.Rows.Where(r => r.Field.Alternative)).Contains("Origem do mapa"), "CSV identifica a origem alternativa");
            Check(snapshot.Data["B1"] == original, "consulta preserva o arquivo base");

            Exception failure = null;
            var thread = new Thread(delegate()
            {
                try
                {
                    using (var form = new AioParameterForm(null, s => { }))
                    {
                        form.LoadDemo(snapshot); form.ShowAlternatives();
                        form.ShowInTaskbar = false; form.Opacity = 0; form.Show(); Application.DoEvents();
                        var grid = Control<DataGridView>(form, "grid");
                        Check(grid.Rows.Count == 20, "interface mostra os vinte alternativos");
                        var row = grid.Rows.Cast<DataGridViewRow>().Single(r => ((AioField)r.Tag).Name == ods.Name);
                        grid.CurrentCell = row.Cells[0];
                        var numeric = Control<NumericUpDown>(form, "numeric");
                        Check(numeric.Visible && numeric.Maximum == 3 && Control<Button>(form, "stage").Enabled,
                            "ODS permite preparar valor bruto de 0 a 3; visivel=" + numeric.Visible + "; max=" + numeric.Maximum +
                            "; preparar=" + Control<Button>(form, "stage").Enabled + "; selecionado=" + ((AioField)grid.CurrentRow.Tag).Name +
                            "; detalhe=" + Control<TextBox>(form, "detail").Text);
                        Check(Control<TextBox>(form, "detail").Text.Contains("INTERPRETAÇÃO ALTERNATIVA"), "detalhes identificam o mapa alternativo");
                        numeric.Value = (decimal)edits[ods.Name];
                        form.GetType().GetMethod("Stage", BindingFlags.Instance | BindingFlags.NonPublic).Invoke(form, null);
                        var staged = Control<Dictionary<string, ulong>>(form, "changes");
                        Check(staged.Count == 1 && staged[ods.Name] == edits[ods.Name], "edicao prepara o campo alternativo correto");
                        Check(!Control<Button>(form, "write").Enabled, "arquivo offline nao habilita gravacao");
                        form.ShowAirConditioning(); form.ShowAlternatives();
                        Check(grid.Rows.Count == 20 && staged.Count == 1 && Control<string>(form, "original") == original, "trocar categoria preserva base e proposta");
                        row = grid.Rows.Cast<DataGridViewRow>().Single(r => ((AioField)r.Tag).Name == screen.Name);
                        grid.CurrentCell = row.Cells[0];
                        Check(Control<ComboBox>(form, "choice").Items.Count == 16, "lista alternativa inclui codigos sem rotulo para permitir restauracao");
                    }
                }
                catch (Exception ex) { failure = ex; }
            });
            thread.SetApartmentState(ApartmentState.STA); thread.Start(); thread.Join();
            if (failure != null) throw new Exception("Interface de alternativos falhou", failure);
            return count;
        }
    }
}
