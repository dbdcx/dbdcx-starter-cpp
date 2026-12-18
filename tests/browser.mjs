export default ({ scalar, run, assertEqual }) => {
    describe('greetings', () => {
        it('greets each row and preserves NULL', async () => {
            const { results } = await scalar({ name: 'hello', rows: [['Zoë'], [null], ['']] });
            assertEqual(results, ['Hello, Zoë!', null, 'Hello!'], 'greetings');
        });

        it('splits on whitespace and skips empty words', async () => {
            const { columns, rows } = await run({ name: 'words', arguments: ['  Ada\tGrace\n'] });
            assertEqual(columns, ['word'], 'columns');
            assertEqual(rows, [['Ada'], ['Grace']], 'words');
        });

        it('returns no rows for an empty line', async () => {
            const { rows } = await run({ name: 'words', arguments: [''] });
            assertEqual(rows, [], 'words');
        });
    });
};
