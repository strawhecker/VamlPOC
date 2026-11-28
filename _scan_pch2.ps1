$root = 'E:\GitRepos\VamlPOC'

$files = Get-ChildItem -Path $root -Recurse -Include *.cpp,*.h,*.hpp,*.cc -File |
    Where-Object { $_.FullName -notmatch '\\(build|build_out|x64|\.git|CMakeFiles|third_party|_deps)\\' }

# Map vaml-relative include name -> absolute file path
$byRel = @{}
foreach ($f in Get-ChildItem -Path (Join-Path $root 'src') -Recurse -Include *.h,*.hpp,*.inc -File) {
    $rel = ($f.FullName -replace '\\','/')
    $i = $rel.IndexOf('/vaml/')
    if ($i -ge 0) { $byRel[$rel.Substring($i + 1)] = $f.FullName }
}
Write-Output "vaml header/inc files indexed: $($byRel.Count)"

# direct include graph per file
$direct = @{}
foreach ($f in $files) {
    $key = $f.FullName
    $incs = New-Object System.Collections.Generic.List[string]
    foreach ($line in [System.IO.File]::ReadAllLines($key)) {
        $m = [regex]::Match($line, '#\s*include\s*[<"](vaml/[^">]+)[">]')
        if ($m.Success) { $incs.Add($m.Groups[1].Value) }
    }
    $direct[$key] = $incs
}

function Get-Closure([string]$start) {
    $seen = New-Object 'System.Collections.Generic.HashSet[string]'
    $stack = New-Object System.Collections.Generic.Stack[string]
    $stack.Push($start)
    while ($stack.Count -gt 0) {
        $cur = $stack.Pop()
        if ($seen.Contains($cur)) { continue }
        [void]$seen.Add($cur)
        if ($direct.ContainsKey($cur)) {
            foreach ($i in $direct[$cur]) { if (-not $seen.Contains($i)) { $stack.Push($i) } }
        } elseif ($byRel.ContainsKey($cur)) {
            $p = $byRel[$cur]
            if ($direct.ContainsKey($p)) { foreach ($i in $direct[$p]) { if (-not $seen.Contains($i)) { $stack.Push($i) } } }
        }
    }
    $seen.Remove($start) | Out-Null
    return $seen
}

# TU set = .cpp/.cc only
$tus = $files | Where-Object { $_.Extension -in '.cpp','.cc' }
Write-Output "translation units: $($tus.Count)"

$reach = @{}
foreach ($tu in $tus) {
    foreach ($h in (Get-Closure $tu.FullName)) {
        if ($reach.ContainsKey($h)) { $reach[$h]++ } else { $reach[$h] = 1 }
    }
}

Write-Output ''
Write-Output '=== TRANSITIVE REACH (how many TUs pull this header in, directly or indirectly) ==='
Write-Output 'reach direct  header'
$reach.GetEnumerator() | Sort-Object -Property Value -Descending | Select-Object -First 200 | ForEach-Object {
    $d = 0
    foreach ($k in $direct.Keys) { if ($direct[$k].Contains($_.Key)) { $d++ } }
    Write-Output ('{0,5} {1,6}  {2}' -f $_.Value, $d, $_.Key)
}
