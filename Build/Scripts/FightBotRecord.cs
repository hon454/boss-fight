using System.Collections.Generic;
using System.IO;
using System.Linq;
using System.Text.Json;

namespace BossFight
{
	public class FightBotFight
	{
		public string Result { get; set; }
		public float AverageFps { get; set; }
		public List<FightBotHitch> Hitches { get; set; }
	}

	public class FightBotHitch
	{
		public float Seconds { get; set; }
		public float Ms { get; set; }
		public string Attack { get; set; }
	}

	/// <summary>
	/// The part of the bot's record (Source/BossFightTuning/BFFightBotRecord.h) that decides the result of the test.
	/// </summary>
	public class FightBotRecord
	{
		/// <summary>
		/// The bot lists only the frames that are longer than this.
		/// </summary>
		public const float ShortestHitchMs = 33.3f;

		public string Result { get; set; }
		public Dictionary<string, string> Settings { get; set; }
		public List<FightBotFight> Fights { get; set; }
		public Dictionary<string, string> Stall { get; set; }

		public static FightBotRecord Load(string File)
		{
			return JsonSerializer.Deserialize<FightBotRecord>(System.IO.File.ReadAllText(File), new JsonSerializerOptions(JsonSerializerDefaults.Web));
		}

		/// <summary>
		/// The first thing that fails the test, in one line. Null when there is none.
		/// </summary>
		public string FindProblem(FightBotConfig Config)
		{
			if (Result == "stuck")
			{
				return "The bot got stuck: " + string.Join(", ", Stall.Select(Pair => $"{Pair.Key}={Pair.Value}"));
			}
			if (Result == "neverLost")
			{
				return "The bot never lost, so the death and the retry were not seen";
			}
			if (Result != "finished" || Fights.Count != Config.Fights)
			{
				return $"The game did not finish its fights: result={Result} fights={Fights.Count}/{Config.Fights}";
			}
			string Resolution = $"{Config.ResX}x{Config.ResY}";
			if (Settings["resolution"] != Resolution || Settings["qualityLevel"] != "3" || Settings["frameRateLimit"] != "60" || Settings["r.VSync"] != "0")
			{
				return $"Wrong settings: resolution={Settings["resolution"]} quality={Settings["qualityLevel"]} limit={Settings["frameRateLimit"]} vsync={Settings["r.VSync"]}";
			}
			return FindSlowFight(Config);
		}

		public string Describe()
		{
			IEnumerable<float> Hitches = Fights.SelectMany(Fight => Fight.Hitches).Select(Hitch => Hitch.Ms);
			string Longest = Hitches.Any() ? $"{Hitches.Max():0.0} ms" : $"under {ShortestHitchMs} ms";
			return $"{Fights.Count} fights, lowest average {Fights.Min(Fight => Fight.AverageFps):0.0} fps, longest frame {Longest}";
		}

		private string FindSlowFight(FightBotConfig Config)
		{
			List<string> Problems = new List<string>();
			for (int Index = 0; Index < Fights.Count; Index++)
			{
				FightBotFight Fight = Fights[Index];
				if (Fight.AverageFps < Config.MinAverageFps)
				{
					Problems.Add($"fight {Index + 1} average {Fight.AverageFps:0.0} fps");
				}
				List<FightBotHitch> Long = Fight.Hitches.Where(Hitch => Hitch.Ms > Config.MaxFrameMs).ToList();
				if (Long.Count > 0)
				{
					FightBotHitch Longest = Long.MaxBy(Hitch => Hitch.Ms);
					string During = string.IsNullOrEmpty(Longest.Attack) ? "" : $" during {Longest.Attack}";
					Problems.Add($"fight {Index + 1} has {Long.Count} long frames, the longest {Longest.Ms:0.0} ms at {Longest.Seconds:0.0} s{During}");
				}
			}
			return Problems.Count == 0 ? null : $"Too slow (limits: average {Config.MinAverageFps} fps, frame {Config.MaxFrameMs} ms): " + string.Join("; ", Problems);
		}
	}
}
