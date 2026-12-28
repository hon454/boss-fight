using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.IO;
using System.Linq;
using AutomationTool;
using Gauntlet;

namespace BossFight
{
	public class FightBotConfig : UnrealTestConfiguration
	{
		[AutoParam(5)]
		public int Fights { get; set; }

		[AutoParam(58.0f)]
		public float MinAverageFps { get; set; }

		[AutoParam(50.0f)]
		public float MaxFrameMs { get; set; }

		/// <summary>
		/// Shows the game in a window. Without it the game renders off screen.
		/// </summary>
		[AutoParam(false)]
		public bool Window { get; set; }

		public string Commit { get; set; }

		public override void ApplyToConfig(UnrealAppConfig AppConfig, UnrealSessionRole ConfigRole, IEnumerable<UnrealSessionRole> OtherRoles)
		{
			base.ApplyToConfig(AppConfig, ConfigRole, OtherRoles);

			GauntletCommandLine CommandLine = AppConfig.CommandLineParams;
			// Gauntlet adds -log on the machine of a user, and that opens a console window.
			CommandLine.RemoveParam("log");
			CommandLine.RemoveParam("stdout");
			CommandLine.RemoveParam("FullStdOutLogOutput");
			AppConfig.DisableStdoutProcessing = true;

			CommandLine.Add("ForceRes");
			// The test measures frame times.
			CommandLine.Add("novsync");
			CommandLine.Add("BFSpeaker", 0);
			CommandLine.Add("BFFightBot", Fights);
			CommandLine.Add("BFBotCommit", Commit);
			CommandLine.Add("BFBotNote", "gauntlet,other-unreal-processes=" + CountOtherUnrealProcesses());
			if (!Window)
			{
				CommandLine.Add("RenderOffscreen");
			}
		}

		private static int CountOtherUnrealProcesses()
		{
			return new[] { "UnrealEditor", "UnrealEditor-Cmd", "BossFight" }.Sum(Name => Process.GetProcessesByName(Name).Length);
		}
	}

	/// <summary>
	/// Runs the fight bot (Source/BossFightTuning/BFFightBotSubsystem.h) in a package. Fails when the game crashes, when the bot gets
	/// stuck and when a fight is slower than the limits. Tools/Run-Gauntlet.ps1 starts it.
	/// </summary>
	public class FightBotTest : UnrealTestNode<FightBotConfig>
	{
		private static readonly TimeSpan CrashCheckInterval = TimeSpan.FromSeconds(10);
		private static readonly TimeSpan CrashExitLimit = TimeSpan.FromSeconds(60);

		private DateTime NextCrashCheck = DateTime.MinValue;
		private DateTime? CrashSeen;

		public FightBotTest(UnrealTestContext InContext) : base(InContext)
		{
		}

		public override FightBotConfig GetConfiguration()
		{
			if (CachedConfig != null)
			{
				return CachedConfig;
			}
			FightBotConfig Config = base.GetConfiguration();
			if (Config.Fights < 1)
			{
				throw new AutomationException("-Fights must be 1 or more.");
			}
			if (Config.MaxFrameMs < FightBotRecord.ShortestHitchMs)
			{
				throw new AutomationException("-MaxFrameMs must be {0} or more. The bot does not list shorter frames.", FightBotRecord.ShortestHitchMs);
			}
			Config.Commit = ReadCommit(Context.Options.Build);
			Config.Map = "/Game/_BossFight/Maps/Arena";
			Config.ResX = 2560;
			Config.ResY = 1440;
			// The bot ends a fight after 15 minutes at the latest.
			Config.MaxDuration = (5 + 17 * Config.Fights) * 60;

			UnrealTestRole Client = Config.RequireRole(UnrealTargetRole.Client);
			// Gauntlet's own cleaning also deletes the Saved folder of the package, with the settings and saves of whoever plays it.
			Client.SkipCleanDeviceArtifacts = true;
			Client.PreConfigureDevice = (Device, Role) => Device.CleanArtifacts();
			return Config;
		}

		/// <summary>
		/// A game that crashes can hang in the crash handler. Gauntlet would then wait until MaxDuration.
		/// </summary>
		public override void TickTest()
		{
			base.TickTest();
			if (GetTestStatus() != TestStatus.InProgress || DateTime.Now < NextCrashCheck)
			{
				return;
			}
			NextCrashCheck = DateTime.Now + CrashCheckInterval;
			if (CrashSeen == null && TestInstance.ClientApps.Any(App => new UnrealLogParser(App.GetLogReader()).GetFatalError() != null))
			{
				CrashSeen = DateTime.Now;
			}
			if (DateTime.Now - CrashSeen > CrashExitLimit)
			{
				Log.Info("The game did not exit after its crash, so the test ends it.");
				MarkTestComplete();
			}
		}

		public override void StopTest(StopReason InReason)
		{
			base.StopTest(InReason);
			string Line = $"{GetTestResult()}: {string.Join("; ", RoleResults.Select(Role => Role.Summary))}";
			File.WriteAllText(Path.Combine(Context.Options.LogDir, "result.txt"), Line);
		}

		protected override UnrealProcessResult GetExitCodeAndReason(StopReason InReason, UnrealLog InLog, UnrealRoleArtifacts InArtifacts, out string ExitReason, out int ExitCode)
		{
			UnrealProcessResult Result = base.GetExitCodeAndReason(InReason, InLog, InArtifacts, out ExitReason, out ExitCode);
			if (Result == UnrealProcessResult.EncounteredFatalError)
			{
				ExitReason = "The game crashed: " + string.Join(" ", InLog.FatalError.Message.Split('\n').Select(Line => Line.Trim())).Trim();
				return Result;
			}
			if (Result != UnrealProcessResult.ExitOk && Result != UnrealProcessResult.TestFailure)
			{
				return Result;
			}

			string RecordFile = Path.Combine(InArtifacts.ArtifactPath, "FightBot", "record.json");
			FightBotRecord Record = File.Exists(RecordFile) ? FightBotRecord.Load(RecordFile) : null;
			string Problem = Record == null ? "The game ended without a record" : Record.FindProblem(CachedConfig);
			if (Problem != null)
			{
				ExitReason = Problem;
				ExitCode = ExitCode == 0 ? -1 : ExitCode;
				// Gauntlet asks for the result before it has the exit code, and would report this as OperationalException.
				SetTestResult(TestResult.Failed);
				return UnrealProcessResult.TestFailure;
			}
			if (Result == UnrealProcessResult.ExitOk)
			{
				ExitReason = Record.Describe();
			}
			return Result;
		}

		private static string ReadCommit(string Package)
		{
			string BuildFile = Path.Combine(Package, "BUILD.txt");
			string Commit = File.Exists(BuildFile) ? File.ReadLines(BuildFile).FirstOrDefault()?.Trim() : null;
			if (string.IsNullOrEmpty(Commit))
			{
				throw new AutomationException("No commit in {0}. Write the commit of the package on its first line.", BuildFile);
			}
			return Commit;
		}
	}
}
