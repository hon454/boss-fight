using System.Collections.Generic;
using System.IO;
using System.Linq;
using Gauntlet;

namespace BossFight
{
	/// <summary>
	/// Finds a package in a folder of any name. Gauntlet's own source only looks at folders whose name starts with "Windows".
	/// </summary>
	public class PackageBuildSource : Win64BuildSource
	{
		public override string BuildName { get { return "BossFightWin64Package"; } }

		public override List<IBuild> GetBuildsAtPath(string InProjectName, string InPath, int MaxRecursion = 3)
		{
			return StagedBuild.CreateFromPath<StagedBuild>(Platform, InProjectName, Path.GetFullPath(InPath), ExecutableExtension, this).ToList<IBuild>();
		}
	}
}
