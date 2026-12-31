using System;
using System.Collections.Generic;

namespace Ck2Net.Api
{
    /// <summary>Entity and collection extension methods over the per-mod co-save store: a handle contributes its persistent engine id, and every collective call returns a materialised snapshot built on the calling game thread.</summary>
    public static class CoSaveExtensions
    {
        /// <summary>Reads this character's stored value for key, or default(T) when the key is missing or unreadable. Game-thread only; off the game thread the call is refused with one log line.</summary>
        public static T Get<T>(this Character entity, string key) => CoSave.GetCharacter<T>(entity, key);

        /// <summary>Stores this character's value for key, replacing an earlier value. Game-thread only; nothing is serialized until a game save.</summary>
        public static void Set<T>(this Character entity, string key, T value) => CoSave.SetCharacter(entity, key, value);

        /// <summary>Reads this character's stored value for key; true only when the key exists and yields a value (a stored null, 0 or false is a value). Game-thread only.</summary>
        public static bool TryGet<T>(this Character entity, string key, out T value) =>
            CoSave.TryGetCharacter(entity, key, out value);

        /// <summary>True when this character has an entry for key, including 0, false, null and an unreadable blob. Game-thread only.</summary>
        public static bool Has(this Character entity, string key) => CoSave.HasCharacter(entity, key);

        /// <summary>Reads this province's stored value for key, or default(T) when the key is missing or unreadable. Game-thread only.</summary>
        public static T Get<T>(this Province entity, string key) => CoSave.GetProvince<T>(entity, key);

        /// <summary>Stores this province's value for key. Game-thread only; nothing is serialized until a game save.</summary>
        public static void Set<T>(this Province entity, string key, T value) => CoSave.SetProvince(entity, key, value);

        /// <summary>Reads this province's stored value for key; true only when the key exists and yields a value. Game-thread only.</summary>
        public static bool TryGet<T>(this Province entity, string key, out T value) =>
            CoSave.TryGetProvince(entity, key, out value);

        /// <summary>True when this province has an entry for key, including 0, false, null and an unreadable blob. Game-thread only.</summary>
        public static bool Has(this Province entity, string key) => CoSave.HasProvince(entity, key);

        /// <summary>Reads this title's stored value for key, or default(T) when the key is missing or unreadable. Game-thread only.</summary>
        public static T Get<T>(this Title entity, string key) => CoSave.GetTitle<T>(entity, key);

        /// <summary>Stores this title's value for key. Game-thread only; nothing is serialized until a game save.</summary>
        public static void Set<T>(this Title entity, string key, T value) => CoSave.SetTitle(entity, key, value);

        /// <summary>Reads this title's stored value for key; true only when the key exists and yields a value. Game-thread only.</summary>
        public static bool TryGet<T>(this Title entity, string key, out T value) =>
            CoSave.TryGetTitle(entity, key, out value);

        /// <summary>True when this title has an entry for key, including 0, false, null and an unreadable blob. Game-thread only.</summary>
        public static bool Has(this Title entity, string key) => CoSave.HasTitle(entity, key);

        /// <summary>The stored values for key of the characters in this collection that have one, as a materialised snapshot in collection order. Game-thread only; off the game thread it returns an empty snapshot with one log line.</summary>
        public static IEnumerable<T> GetAll<T>(this IEnumerable<Character> entities, string key) =>
            CoSave.CollectValues<T, Character>(entities, key, CoSaveEntityKind.Character, "Character.GetAll",
                static entity => entity.Id,
                static (int id, out Character entity) =>
                {
                    entity = Characters.ById(id);
                    return entity.IsValid;
                });

        /// <summary>The same snapshot paired with the character that holds each value.</summary>
        public static IEnumerable<(Character Entity, T Value)> GetAllWithEntities<T>(this IEnumerable<Character> entities,
            string key) =>
            CoSave.CollectPairs<T, Character>(entities, key, CoSaveEntityKind.Character, "Character.GetAllWithEntities",
                static entity => entity.Id,
                static (int id, out Character entity) =>
                {
                    entity = Characters.ById(id);
                    return entity.IsValid;
                });

        /// <summary>The stored values for key of the provinces in this collection that have one, as a materialised snapshot in collection order. Game-thread only.</summary>
        public static IEnumerable<T> GetAll<T>(this IEnumerable<Province> entities, string key) =>
            CoSave.CollectValues<T, Province>(entities, key, CoSaveEntityKind.Province, "Province.GetAll",
                static entity => entity.Id,
                static (int id, out Province entity) =>
                {
                    entity = Ck2NetRuntime.ProvinceFromId(id);
                    return id > 0;
                });

        /// <summary>The same snapshot paired with the province that holds each value.</summary>
        public static IEnumerable<(Province Entity, T Value)> GetAllWithEntities<T>(this IEnumerable<Province> entities,
            string key) =>
            CoSave.CollectPairs<T, Province>(entities, key, CoSaveEntityKind.Province, "Province.GetAllWithEntities",
                static entity => entity.Id,
                static (int id, out Province entity) =>
                {
                    entity = Ck2NetRuntime.ProvinceFromId(id);
                    return id > 0;
                });

        /// <summary>The stored values for key of the titles in this collection that have one, as a materialised snapshot in collection order. Game-thread only.</summary>
        public static IEnumerable<T> GetAll<T>(this IEnumerable<Title> entities, string key) =>
            CoSave.CollectValues<T, Title>(entities, key, CoSaveEntityKind.Title, "Title.GetAll",
                static entity => entity.Id,
                static (int id, out Title entity) =>
                {
                    entity = Title.Get(id);
                    return entity.Id >= 0;
                });

        /// <summary>The same snapshot paired with the title that holds each value.</summary>
        public static IEnumerable<(Title Entity, T Value)> GetAllWithEntities<T>(this IEnumerable<Title> entities,
            string key) =>
            CoSave.CollectPairs<T, Title>(entities, key, CoSaveEntityKind.Title, "Title.GetAllWithEntities",
                static entity => entity.Id,
                static (int id, out Title entity) =>
                {
                    entity = Title.Get(id);
                    return entity.Id >= 0;
                });
    }
}
