$root = 'E:\GitRepos\VamlPOC'

# 1. Every public vaml header on disk
$headers = Get-ChildItem -Path (Join-Path $root 'src') -Recurse -Include *.h,*.hpp -File |
    Where-Object { $_.FullName -match '\\include\\vaml\\' }

Write-Output "=== PUBLIC VAML HEADERS ON DISK: $($headers.Count) ==="
$headers | ForEach-Object {
    $rel = $_.FullName.Substring($root.Length + 1) -replace '\\', '/'
    $idx = $rel.IndexOf('vaml/')
    $rel.Substring($idx)
} | Sort-Object | ForEach-Object { Write-Output $_ }

# 2. Include frequency across all project sources
Write-Output ''
Write-Output '=== #include "vaml/..." FREQUENCY ==='
$files = Get-ChildItem -Path $root -Recurse -Include *.cpp,*.h,*.hpp,*.cc -File |
    Where-Object { $_.FullName -notmatch '\\(build|build_out|x64|\.git|CMakeFiles|third_party|_deps)\\' }

$map = @{}
foreach ($f in $files) {
    foreach ($line in [System.IO.File]::ReadAllLines($f.FullName)) {
        $m = [regex]::Match($line, '#\s*include\s*[<"](vaml/[^">]+)[">]')
        if ($m.Success) {
            $k = $m.Groups[1].Value
            if ($map.ContainsKey($k)) { $map[$k]++ } else { $map[$k] = 1 }
        }
    }
}

$map.GetEnumerator() |
    Sort-Object -Property Value -Descending |
    ForEach-Object { Write-Output ('{0,5}  {1}' -f $_.Value, $_.Key) }
