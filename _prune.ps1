# One-shot prune: physically remove the SUPERSEDED (duplicate-of-hybrid) sprint blocks.
# Bounded: each removed block = its '## Sprint 11xx' line up to (not including) the next line starting with '## '.
# Writes UTF-8 (no BOM). No commit.
$p = 'E:\GitRepos\VamlPOC\docs\roadmap.md'
$enc = New-Object System.Text.UTF8Encoding($false)
$lines = [System.IO.File]::ReadAllLines($p, $enc)

$removePrefixes = @(
  '## Sprint 11af [',
  '## Sprint 11ag [',
  '## Sprint 11as [',
  '## Sprint 11ba [',
  '## Sprint 11bj [',
  '## Sprint 11bw [',
  '## Sprint 11bz [',
  '## Sprint 11ca [',
  '## Sprint 11cb [',
  '## Sprint 11cm [',
  '## Sprint 11cn [',
  '## Sprint 11co/11cp/11cq/11cr'
)

$out = New-Object System.Collections.Generic.List[string]
$i = 0
$removed = 0
while ($i -lt $lines.Count) {
  $ln = $lines[$i]
  $isRem = $false
  foreach ($pref in $removePrefixes) {
    if ($ln.StartsWith($pref)) { $isRem = $true; break }
  }
  if ($isRem) {
    $out.Add('## [REMOVED-BY-HYBRID] -- was: ' + $ln.Trim() + '  (do not execute; superseded by SEGMENT/REWRITE -- see HYBRID SUPERSESSION at top)')
    $removed++
    $i++
    # skip this sprint's body up to the next level-2 heading
    while ($i -lt $lines.Count -and -not $lines[$i].StartsWith('## ')) { $i++ }
  } else {
    $out.Add($ln)
    $i++
  }
}

[System.IO.File]::WriteAllLines($p, $out, $enc)
Write-Output ("blocks removed: " + $removed)
Write-Output ("lines before: " + $lines.Count + "  after: " + $out.Count)
