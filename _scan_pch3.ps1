$root = 'E:\GitRepos\VamlPOC'
$files = Get-ChildItem -Path $root -Recurse -Include *.cpp,*.h,*.hpp,*.cc -File |
    Where-Object { $_.FullName -notmatch '\\(build|build_out|x64|\.git|CMakeFiles|third_party|_deps)\\' }

$byRel = @{}
foreach ($f in Get-ChildItem -Path (Join-Path $root 'src') -Recurse -Include *.h,*.hpp,*.inc -File) {
    $rel = ($f.FullName -replace '\\','/'); $i = $rel.IndexOf('/vaml/')
    if ($i -ge 0) { $byRel[$rel.Substring($i + 1)] = $f.FullName }
}
$direct = @{}
foreach ($f in $files) {
    $incs = New-Object System.Collections.Generic.List[string]
    foreach ($line in [System.IO.File]::ReadAllLines($f.FullName)) {
        $m = [regex]::Match($line, '#\s*include\s*[<"](vaml/[^">]+)[">]')
        if ($m.Success) { $incs.Add($m.Groups[1].Value) }
    }
    $direct[$f.FullName] = $incs
}
function Get-Closure([string]$start) {
    $seen = New-Object 'System.Collections.Generic.HashSet[string]'
    $stack = New-Object System.Collections.Generic.Stack[string]; $stack.Push($start)
    while ($stack.Count -gt 0) {
        $cur = $stack.Pop(); if ($seen.Contains($cur)) { continue }; [void]$seen.Add($cur)
        if ($direct.ContainsKey($cur)) { foreach ($i in $direct[$cur]) { if (-not $seen.Contains($i)) { $stack.Push($i) } } }
        elseif ($byRel.ContainsKey($cur)) { $p = $byRel[$cur]; if ($direct.ContainsKey($p)) { foreach ($i in $direct[$p]) { if (-not $seen.Contains($i)) { $stack.Push($i) } } } }
    }
    $seen.Remove($start) | Out-Null; return $seen
}
$tus = $files | Where-Object { $_.Extension -in '.cpp','.cc' }
$reach = @{}; $sizes = New-Object System.Collections.Generic.List[int]
foreach ($tu in $tus) {
    $c = Get-Closure $tu.FullName
    $sizes.Add($c.Count)
    foreach ($h in $c) { if ($reach.ContainsKey($h)) { $reach[$h]++ } else { $reach[$h] = 1 } }
}
$avg = [math]::Round(($sizes | Measure-Object -Average).Average, 1)
$max = ($sizes | Measure-Object -Maximum).Maximum
$min = ($sizes | Measure-Object -Minimum).Minimum
Write-Output "TUs=$($tus.Count)  avg vaml headers pulled per TU=$avg  min=$min  max=$max"
Write-Output "distinct vaml headers ever pulled = $($reach.Count) of $($byRel.Count) on disk"

Write-Output ''
Write-Output '=== REACH >= 100 (add all of these) : count ='
($reach.GetEnumerator() | Where-Object { $_.Value -ge 100 } | Measure-Object).Count
Write-Output '=== REACH 20-99 : count ='
($reach.GetEnumerator() | Where-Object { $_.Value -ge 20 -and $_.Value -lt 100 } | Measure-Object).Count
Write-Output '=== REACH 1-19 : count ='
($reach.GetEnumerator() | Where-Object { $_.Value -ge 1 -and $_.Value -lt 20 } | Measure-Object).Count

Write-Output ''
Write-Output '=== REACH 1-19 LIST (marginal; add only to kill rebuild churn) ==='
$reach.GetEnumerator() | Where-Object { $_.Value -ge 1 -and $_.Value -lt 20 } | Sort-Object Value -Descending | ForEach-Object { Write-Output ('{0,5}  {1}' -f $_.Value, $_.Key) }

Write-Output ''
Write-Output '=== NEVER PULLED BY ANY TU (reach 0 — do NOT add) ==='
$never = $byRel.Keys | Where-Object { -not $reach.ContainsKey($_) } | Sort-Object
Write-Output "count = $(($never | Measure-Object).Count)"
$never | ForEach-Object { Write-Output "  $_" }
