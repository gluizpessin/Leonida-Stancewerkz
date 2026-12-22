from pathlib import Path
import json
root=Path(__file__).resolve().parents[1]
rel=Path('data.rpf/8410e9bb60b98d7e.rpf')
for patch in sorted((root/'patch-data').glob('*.json')):
    original=json.loads((root/'local-inputs'/rel/patch.name).read_text(encoding='utf-8-sig'))
    added=json.loads(patch.read_text(encoding='utf-8-sig'))
    assert len(original)==({'5d9e90b6d1695111.zldbmt.json':1396,'78e15e94a3da6455.zldbmt.json':4955}[patch.name]),'Unexpected original label count'
    assert not original.keys() & added.keys(),'Localization key collision; refusing to overwrite original labels.'
    target=root/'stance-label-mod-staging'/rel/patch.name
    target.parent.mkdir(parents=True,exist_ok=True)
    target.write_text(json.dumps({**original,**added},ensure_ascii=False,indent=2)+'\n',encoding='utf8')
    print('Prepared',patch.name,len(added),'new labels')
