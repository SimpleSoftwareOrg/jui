import { createRequire } from "node:module";
import { pathToFileURL } from "node:url";

const [, , modulePath, seedHex, mode, level] = process.argv;
const { Hct, SchemeTonalSpot, MaterialDynamicColors, argbFromHex } = await import(pathToFileURL(modulePath).href);

const roles = ["background", "onBackground", "surface", "surfaceDim", "surfaceBright", "surfaceContainerLowest", "surfaceContainerLow", "surfaceContainer",
  "surfaceContainerHigh", "surfaceContainerHighest", "onSurface", "surfaceVariant", "onSurfaceVariant", "inverseSurface", "inverseOnSurface", "outline",
  "outlineVariant", "shadow", "scrim", "surfaceTint", "inversePrimary", "primary", "onPrimary", "primaryContainer", "onPrimaryContainer", "secondary",
  "onSecondary", "secondaryContainer", "onSecondaryContainer", "tertiary", "onTertiary", "tertiaryContainer", "onTertiaryContainer", "error", "onError",
  "errorContainer", "onErrorContainer"];

const scheme = new SchemeTonalSpot(Hct.fromInt(argbFromHex(seedHex)), mode === "dark", Number(level), "2021");
const dynamic = new MaterialDynamicColors();
for (const role of roles) {
  const argb = dynamic[role]().getArgb(scheme);
  console.log(role + "\t" + (argb & 0xffffff).toString(16).padStart(6, "0"));
}
