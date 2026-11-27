$root=Join-Path $PSScriptRoot 'doc'
$nodes=@{}
Get-Content "$root/nodes.csv" | ForEach-Object {$v=$_ -split ',';$nodes[[int]$v[0]]=@([double]$v[1],[double]$v[2])}
$b64=[Convert]::ToBase64String([IO.File]::ReadAllBytes("$root/image1.png"))
$svg='<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 1415 864"><style>.road{stroke:#d22f54;stroke-width:3;fill:none;opacity:.8}.bridge{stroke:#6523b4;stroke-width:5}.active{stroke:#008b55;stroke-width:7;opacity:1}.edgeLabel{font:bold 12px Arial;fill:#8b1432;text-anchor:middle;dominant-baseline:central}.nodeLabel{font:bold 11px Arial;fill:white;text-anchor:middle;dominant-baseline:central}</style><image href="data:image/png;base64,'+$b64+'" width="1415" height="864"/><rect width="1415" height="864" fill="white" opacity=".3"/>'
# Изгибы видимых дорог; это геометрия рисунка, набор связей задает roads.txt.
$bends=@{
 '45-2'='15,455 4,380 12,300 40,236';
 '45-14'='77,418 118,371 175,344 257,331';
 '14-27'='439,379 484,390';
 '27-17'='690,296 745,269';
 '18-46'='798,153 821,199';
 '46-24'='905,247 963,267';
 '19-20'='920,53 949,45 1020,73';
 '4-5'='222,148 278,160';
 '29-40'='611,615 657,588';
 '30-32'='1060,467 1150,474';
 '29-41'='619,639 682,638'
}
$roads=@();$labels=@();$used=@();$id=0
foreach($line in Get-Content (Join-Path $PSScriptRoot 'roads.txt')){
    $id++;$v=$line -split ' ';$a=[int]$v[0];$b=[int]$v[1];$p=$nodes[$a];$q=$nodes[$b]
    $cls=if($v[2] -eq '1'){'road bridge'}else{'road'}
        $path='M '+$p[0]+' '+$p[1]
    $key="$a-$b"
    if($bends.ContainsKey($key)){foreach($point in $bends[$key].Split(' ')){$xy=$point.Split(',');$path+=' L '+$xy[0]+' '+$xy[1]}}
    $path+=' L '+$q[0]+' '+$q[1]
    $svg+='<path id="road-'+$id+'" class="'+$cls+'" d="'+$path+'"><title>R'+$id+': '+$a+' ↔ '+$b+'</title></path>'
        $cx=($p[0]+$q[0])/2;$cy=($p[1]+$q[1])/2
    if($bends.ContainsKey($key)){
        $vertices=@();$vertices+= ,$p
        foreach($point in $bends[$key].Split(' ')){$xy=$point.Split(',');$vertices+= ,@([double]$xy[0],[double]$xy[1])}
        $vertices+= ,$q;$length=0;$lengths=@()
        for($j=1;$j -lt $vertices.Count;$j++){$dx=$vertices[$j][0]-$vertices[$j-1][0];$dy=$vertices[$j][1]-$vertices[$j-1][1];$part=[Math]::Sqrt($dx*$dx+$dy*$dy);$lengths+=$part;$length+=$part}
        $remaining=$length/2
        for($j=0;$j -lt $lengths.Count;$j++){if($remaining -le $lengths[$j]){$f=$remaining/$lengths[$j];$cx=$vertices[$j][0]+$f*($vertices[$j+1][0]-$vertices[$j][0]);$cy=$vertices[$j][1]+$f*($vertices[$j+1][1]-$vertices[$j][1]);break};$remaining-=$lengths[$j]}
        $cx=[Math]::Round($cx,1);$cy=[Math]::Round($cy,1)
    }
    foreach($offset in @(@(0,-12),@(0,12),@(20,0),@(-20,0),@(0,-24),@(0,24),@(25,18),@(-25,-18),@(0,-36),@(0,36),@(40,-24),@(-40,-24),@(40,24),@(-40,24),@(0,-50),@(0,50),@(55,0),@(-55,0))){
        $x=[Math]::Max(18,[Math]::Min(1397,$cx+$offset[0]));$y=[Math]::Max(11,[Math]::Min(853,$cy+$offset[1]));$ok=$true
        foreach($u in $used){if([Math]::Abs($x-$u[0]) -lt 37 -and [Math]::Abs($y-$u[1]) -lt 19){$ok=$false}}
        foreach($n in $nodes.Values){if([Math]::Abs($x-$n[0]) -lt 27 -and [Math]::Abs($y-$n[1]) -lt 20){$ok=$false}}
        if($ok){break}
    }
    $used+= ,@($x,$y)
    $labels+='<line x1="'+$cx+'" y1="'+$cy+'" x2="'+$x+'" y2="'+$y+'" stroke="#8b1432" stroke-width=".7"/><rect x="'+($x-16)+'" y="'+($y-9)+'" width="32" height="18" rx="4" fill="white" stroke="#d22f54"/><text class="edgeLabel" x="'+$x+'" y="'+$y+'">R'+$id+'</text>'
    $roads+=@{id=$id;from=$a;to=$b;forward=2*$id-1;reverse=2*$id;bridge=($v[2] -eq '1')}
}
$svg+=($labels -join '')
foreach($id in 1..$nodes.Count){$p=$nodes[$id];$svg+='<circle cx="'+$p[0]+'" cy="'+$p[1]+'" r="10" fill="#165596" stroke="white"/><text class="nodeLabel" x="'+$p[0]+'" y="'+$p[1]+'">'+$id+'</text>'}
$svg+='</svg>'
[IO.File]::WriteAllText("$root/roads-map.svg",$svg)
$options='<option value="0">Все участки</option>'
$rows="road_id,from,to,forward_direction,reverse_direction,bridge`n"
foreach($r in $roads){$options+='<option value="'+$r.id+'">R'+$r.id+' — '+$r.from+' ↔ '+$r.to+'</option>';$rows+=(@($r.id,$r.from,$r.to,$r.forward,$r.reverse,[int]$r.bridge) -join ',')+"`n"}
[IO.File]::WriteAllText("$root/road-index.csv",$rows)
$json=ConvertTo-Json -InputObject $roads -Compress
$html=@'
<!doctype html><html lang="ru"><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1"><title>Участки дорог — лабораторная 3</title>
<style>body{margin:20px;font:16px Arial;color:#172b42;background:white}h1{font-size:24px;margin:0 0 10px}p{margin:8px 0}svg{width:100%;height:auto;display:block}select{padding:8px;font:inherit}#detail{min-height:24px}.legend{display:flex;gap:24px;flex-wrap:wrap}.blue{color:#165596}.red{color:#bd2348}.purple{color:#6523b4}a{color:#165596}</style>
<h1>Участки roads.txt на исходной карте</h1>
<p class="legend"><span class="blue">● 1–53 — перекрёстки</span><span class="red">R1–R75 — дороги, номера строк roads.txt</span><span class="purple">Фиолетовые — мосты</span></p>
<p>Линии показывают связи графа между узлами; изгибы и реальные границы дорог не воспроизводятся.</p>
<label for="select">Выделить участок: </label><select id="select">OPTIONS</select>
<p id="detail" aria-live="polite">Каждая дорога двусторонняя. При выборе показаны номера направлений D в CSV.</p>
MAP
<p><a href="roads-map.svg">Открыть карту в полном размере</a> · <a href="road-index.csv">Таблица номеров участков и направлений</a></p>
<script>const roads=DATA;document.getElementById('select').addEventListener('change',function(){document.querySelectorAll('.road').forEach(p=>p.classList.remove('active'));const r=roads.find(r=>r.id===Number(this.value));if(!r){document.getElementById('detail').textContent='Все 75 дороги показаны на карте.';return;}document.getElementById('road-'+r.id).classList.add('active');document.getElementById('detail').textContent='R'+r.id+': D'+r.forward+' — '+r.from+' → '+r.to+'; D'+r.reverse+' — '+r.to+' → '+r.from+'. Вместимость каждого направления: '+(r.bridge?40:60)+' машин.';});</script></html>
'@
$html=$html.Replace('OPTIONS',$options).Replace('MAP',$svg).Replace('DATA',$json)
[IO.File]::WriteAllText("$root/map.html",$html)
