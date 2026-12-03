// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: Â© 2025 HSE AG, <opensource@hseag.com>

using System;
using System.IO;
using System.Text.Json;
using System.Text.Json.Nodes;

namespace Hse.EviDense;

/// <summary>
/// Reusable blank-correction profile with an optional comment.
/// </summary>
public class BlankCorrectionProfile(BlankCorrection blankCorrection, string? comment = null)
{
    public BlankCorrection BlankCorrection { get; set; } = blankCorrection;

    public string? Comment { get; set; } = comment;

    public override string ToString()
    {
        return $"blank_correction:{BlankCorrection} comment:{Comment}";
    }

    public JsonNode ToJson()
    {
        if (BlankCorrection == null)
        {
            throw new InvalidOperationException("Blank correction profile has no blank correction");
        }

        return new JsonObject
        {
            [Dict.COMMENT] = Comment,
            [Dict.BLANK_CORRECTION] = BlankCorrection.ToJson(),
        };
    }

    public void Save(string filename)
    {
        using StreamWriter writer = new(filename);
        writer.Write(ToJson().ToJsonString(new JsonSerializerOptions { WriteIndented = true }));
    }

    public static BlankCorrectionProfile Load(string filename)
    {
        JsonNode? node = JsonNode.Parse(File.ReadAllText(filename));
        return FromJson(node);
    }

    public static BlankCorrectionProfile FromJson(JsonNode? node)
    {
        ArgumentNullException.ThrowIfNull(node);

        JsonNode? blankCorrectionNode = node[Dict.BLANK_CORRECTION] ?? node["factors"]
            ?? throw new InvalidOperationException("Blank correction profile JSON does not contain blank correction");
        return new BlankCorrectionProfile(global::Hse.EviDense.BlankCorrection.FromJson(blankCorrectionNode), node[Dict.COMMENT]?.GetValue<string>());
    }

    public static BlankCorrectionProfile FromRun(string filename, string? comment = null)
    {
        JsonNode? node = JsonNode.Parse(File.ReadAllText(filename));
        JsonNode? parameters = (node?[Dict.PARAMETERS]) ?? throw new InvalidOperationException("Run JSON does not contain parameters");
        JsonNode? blankCorrectionNode = parameters[Dict.BLANK_CORRECTION] ?? parameters["factors"]
            ?? throw new InvalidOperationException("Run JSON does not contain blank correction");
        return new BlankCorrectionProfile(global::Hse.EviDense.BlankCorrection.FromJson(blankCorrectionNode), comment ?? node?[Dict.COMMENT]?.GetValue<string>());
    }
}

