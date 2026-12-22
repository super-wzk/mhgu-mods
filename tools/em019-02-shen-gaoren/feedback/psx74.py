def psx(data):
 out=[];a=b=0;filters=((0,0),(60,0),(115,-52),(98,-55),(122,-60))
 for pos in range(0,len(data),16):
  head,flag=data[pos:pos+2]
  if flag==7:break
  shift=head&15;predictor=head>>4;assert predictor<5 and shift<=12
  p,q=filters[predictor]
  for byte in data[pos+2:pos+16]:
   for nib in (byte&15,byte>>4):
    if nib>=8:nib-=16
    value=max(-32768,min(32767,(nib<<12>>shift)+((a*p+b*q+32)>>6)))
    out.append(value);b,a=a,value
  if flag&1:break
 return out
