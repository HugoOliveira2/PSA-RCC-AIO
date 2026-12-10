using System;
using System.Collections.Generic;
using System.IO;
using System.Linq;
using System.Reflection;
using System.Threading;
using System.Windows.Forms;

namespace AioAssist
{
    internal static class AioParameterCategoryTests
    {
        private static int count;
        private static void Check(bool condition, string message)
        { if (!condition) throw new Exception("Categoria AC: " + message); ++count; }
        private static T Control<T>(object form, string name)
        { return (T)form.GetType().GetField(name, BindingFlags.Instance | BindingFlags.NonPublic).GetValue(form); }
        internal static int Run()
        {
            count = 0;
            var map = AioMap.Load();
            var ac = AioParameterCatalog.Filter(map.Fields, true, "").ToList();
            Check(ac.Count == 25 && ac.Select(f => f.Name).Distinct().Count() == 25, "25 campos sem duplicatas");
            Check(map.Fields.Where(f => f.Bits.StartsWith("165.") || f.Bits.StartsWith("166.") || f.Bits.StartsWith("167.") || f.Bits.StartsWith("168.")).All(AioParameterCatalog.IsAirConditioning), "bloco de climatização completo");
            Check(map.Fields.Where(f => f.Name.Contains("AIR_CONDITIONING") || f.Name.Contains("AIR_BLOWER") || f.Name.Contains("PRECOND")).All(AioParameterCatalog.IsAirConditioning), "tipos, ventilador e pré-condicionamento incluídos");
            Check(AioParameterCatalog.Filter(map.Fields, false, "").Count() == 292, "Todos preserva o catálogo completo");
            Check(!ac.Any(f => f.Name.Contains("CAMERA") || f.Name.Contains("AMBIANCE")), "câmera e temas ficam fora do AC");
            Check(AioParameterCatalog.Filter(map.Fields, true, "AC MAX").Single().Name == "PRESENCE_AIR_CONDITIONING_TEMPERATURE_INCREASE", "AC MAX encontra o campo confirmado");
            Check(AioParameterCatalog.Filter(map.Fields, true, "ventilacao").Any(f => f.Name == "AIR_BLOWER_CONTROL_INCREASE_TOUCH_BUTTON"), "busca sem acento");
            Check(AioParameterCatalog.Filter(map.Fields, true, "TOUCH_BUTTON_AIR_BLOWER_CONTROL").Single().Name == "TOUCH_BUTTON_AIR_BLOWER_CONTROL", "identificador técnico continua pesquisável");
            var data = new byte[180]; data[165] = 0x63;
            var proposed = map.Apply(data, new Dictionary<string, ulong> { { "TOUCH_BUTTON_AIR_BLOWER_CONTROL", 1 } });
            Check(proposed[165] == 0x67 && proposed.Where((b, i) => b != data[i]).Count() == 1, "ventilador conserva endereço e máscara");
            proposed = map.Apply(data, new Dictionary<string, ulong> { { "PRESENCE_AIR_CONDITIONING_TEMPERATURE_INCREASE", 1 } });
            Check(proposed[165] == 0x73 && proposed.Where((b, i) => b != data[i]).Count() == 1, "AC MAX conserva endereço e máscara");
            Exception failure = null;
            var thread = new Thread(delegate()
            {
                try
                {
                    using (var form = new AioParameterForm(null, s => { }))
                    {
                        var sample = OfflineData.Load(Path.Combine(AppDomain.CurrentDomain.BaseDirectory, "..", "examples", "leitura-anonimizada.json"));
                        form.LoadDemo(sample);
                        form.ShowInTaskbar = false; form.Opacity = 0; form.Show(); Application.DoEvents();
                        var grid = Control<DataGridView>(form, "grid"); var category = Control<ComboBox>(form, "category");
                        var search = Control<TextBox>(form, "search"); var choice = Control<ComboBox>(form, "choice");
                        var changes = Control<Dictionary<string, ulong>>(form, "changes");
                        string original = Control<string>(form, "original");
                        search.Clear(); // LoadDemo abre originalmente na busca de temas.
                        Check(grid.Rows.Count == 312 && changes.Count == 0, "abertura offline mostra principais e alternativos sem preparar alterações");
                        form.ShowAirConditioning();
                        Check(grid.Rows.Count == 25 && changes.Count == 0, "categoria filtra sem editar B1");
                        Check(Convert.ToString(category.SelectedItem) == "Ar-condicionado", "nome da categoria selecionada");
                        Check(grid.Rows.Cast<DataGridViewRow>().Any(r => Convert.ToString(r.Cells[0].Value) == "PRESENCE_AIR_CONDITIONING_TEMPERATURE_INCREASE"), "identificador original da6.1 exibido sem traducao");
                        var row = grid.Rows.Cast<DataGridViewRow>().Single(r => ((AioField)r.Tag).Name == "TOUCH_BUTTON_AIR_BLOWER_CONTROL");
                        grid.CurrentCell = row.Cells[0]; choice.SelectedIndex = 1;
                        form.GetType().GetMethod("Stage", BindingFlags.Instance | BindingFlags.NonPublic).Invoke(form, null);
                        Check(changes.Count == 1 && changes.ContainsKey("TOUCH_BUTTON_AIR_BLOWER_CONTROL"), "preparação usa a chave original");
                        category.SelectedIndex = 0; search.Text = "AMBIANCE";
                        Check(grid.Rows.Count > 0 && changes.Count == 1, "trocar categoria e busca preserva proposta pendente");
                        form.ShowAirConditioning();
                        Check(grid.Rows.Count == 25 && Control<string>(form, "original") == original && changes.Count == 1, "retornar ao AC preserva base e proposta");
                        Check(!Control<Button>(form, "write").Enabled, "filtrar offline não habilita gravação");
                        search.Text = "campo inexistente 12345";
                        Check(grid.Rows.Count == 0 && !Control<Button>(form, "stage").Enabled && Control<TextBox>(form, "detail").Text == "", "busca vazia limpa seleção e bloqueia preparação");
                    }
                }
                catch (Exception ex) { failure = ex; }
            });
            thread.SetApartmentState(ApartmentState.STA); thread.Start(); thread.Join();
            if (failure != null) throw new Exception("Teste da interface AC falhou", failure);
            return count;
        }
    }
}
