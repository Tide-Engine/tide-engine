using System;
using System.Collections;
using System.Reflection;
using UnityEditor;
using UnityEngine;
using Tide.Unity;

namespace Tide.Editor
{
    // A local singleton's component's inspector: Unity's own, its fields as authored, and in Play the singleton's values,
    // which an edit writes into the singleton again (TideSingletonComponent); what Unity doesn't keep (a map, a grid)
    // follows in Play, read-only, as a Tide component's local fields do.
    [CustomEditor(typeof(TideSingletonComponent), true)]
    [CanEditMultipleObjects]
    sealed class TideSingletonComponentEditor : UnityEditor.Editor
    {
        public override void OnInspectorGUI()
        {
            DrawDefaultInspector();
            if (!EditorApplication.isPlaying || targets.Length != 1) return;
            var shown = Array.FindAll(target.GetType().GetFields(BindingFlags.Instance | BindingFlags.Public), f => f.IsNotSerialized);
            if (shown.Length == 0) return;
            EditorGUILayout.Space();
            EditorGUILayout.LabelField("Read in Play", EditorStyles.boldLabel);
            using (new EditorGUI.DisabledScope(true))
            {
                foreach (var f in shown)
                {
                    var value = f.GetValue(target);
                    var label = ObjectNames.NicifyVariableName(f.Name);
                    if (value is ICollection items) EditorGUILayout.LabelField(label, $"{items.Count} items");
                    else EditorGUILayout.LabelField(label, value != null ? value.ToString() : "none");
                }
            }
        }

        public override bool RequiresConstantRepaint() => EditorApplication.isPlaying;
    }
}
