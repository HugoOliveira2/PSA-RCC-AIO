using System;
using System.Collections.Generic;
using System.IO;
using System.Linq;
using System.Reflection;
using System.Text;
using System.Text.RegularExpressions;

namespace AioAssist
{
    internal static class AioAlternativeFields
    {
        internal static List<AioField> Load(AioMap map)
        {
            string json;
            using (var stream = Assembly.GetExecutingAssembly().GetManifestResourceStream("aio-b1-alternatives.json"))
            using (var reader = new StreamReader(stream, Encoding.UTF8)) json = reader.ReadToEnd();
            var root = OfflineData.Object(OfflineData.Serializer().DeserializeObject(json));
            if (OfflineData.StringValue(root, "schema") != "aio-b1-alternatives-v1" || Convert.ToInt32(root["length"]) != 180 ||
                OfflineData.StringValue(root, "sourceSha256") != map.SourceHash)
                throw new FormatException("Catálogo alternativo incompatível com a fonte B1.");
            var fields = new List<AioField>();
            foreach (var item in (object[])root["fields"])
            {
                var data = OfflineData.Object(item); string bits = OfflineData.StringValue(data, "bits");
                var match = Regex.Match(bits, @"^(\d+)\.([0-7])(?:-(\d+)\.([0-7]))?$");
                if (!match.Success) throw new FormatException("Posição alternativa inválida: " + bits);
                int start = (int.Parse(match.Groups[1].Value) - 1) * 8 + 7 - int.Parse(match.Groups[2].Value);
                int end = match.Groups[3].Success ? (int.Parse(match.Groups[3].Value) - 1) * 8 + 7 - int.Parse(match.Groups[4].Value) : start;
                if (start < 0 || end < start || end >= 1440) throw new FormatException("Campo alternativo fora da B1.");
                var field = new AioField { Name = OfflineData.StringValue(data, "name"), Description = OfflineData.StringValue(data, "description"),
                    Bits = bits, Type = OfflineData.StringValue(data, "type"), Start = start, Width = end - start + 1,
                    Alternative = true, SourceNote = OfflineData.StringValue(data, "sourceNote") };
                field.Editable = field.Width <= 32 && (field.Type == "bool" || field.Type == "uint" || field.Type == "enum");
                foreach (var choice in OfflineData.Object(data["choices"]))
                    field.Choices.Add(ulong.Parse(choice.Key, System.Globalization.CultureInfo.InvariantCulture), Convert.ToString(choice.Value));
                fields.Add(field);
            }
            if (fields.Count != 20 || fields.Select(f => f.Name).Distinct().Count() != fields.Count || fields.Any(f => map.Fields.Any(p => p.Name == f.Name)))
                throw new FormatException("Catálogo alternativo incompleto ou duplicado.");
            return fields;
        }
    }
}
