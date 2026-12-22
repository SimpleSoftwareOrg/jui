export const catalogId = 'https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json';

const products = [
  { id: 'beer', name: 'Beer 0.5 l', price: 4.5, icon: 'favorite' },
  { id: 'cocktail', name: 'Cocktail', price: 9 },
  { id: 'shot', name: 'Shot', price: 3.5 },
  { id: 'water', name: 'Water', price: 2 },
  { id: 'coffee', name: 'Coffee', price: 2.5 },
  { id: 'entry', name: 'Entry ticket', price: 10 },
];

const money = (path) => ({ '@call': 'formatNumber', args: { value: { '@path': path }, decimals: 2, grouping: true } });

function components() {
  return [
    { id: 'root', component: 'Column', children: ['catalogue', 'order'] },
    { id: 'catalogue', component: 'List', weight: 1, children: { path: '/products', componentId: 'product' } },
    { id: 'product', component: 'Button', child: 'product_body', action: { event: { name: 'add', context: { id: { '@path': 'id' } } } } },
    { id: 'product_body', component: 'Row', justify: 'spaceBetween', align: 'center', children: ['product_name', 'product_price'] },
    { id: 'product_name', component: 'Text', text: { '@path': 'name' } },
    { id: 'product_price', component: 'Text', text: money('price'), variant: 'caption' },
    { id: 'order', component: 'Card', child: 'order_body' },
    { id: 'order_body', component: 'Column', children: ['order_title', 'lines', 'rule', 'total_row', 'status', 'actions'] },
    { id: 'order_title', component: 'Text', text: 'Order' },
    { id: 'lines', component: 'Column', children: { path: '/cart', componentId: 'line' } },
    { id: 'line', component: 'Row', justify: 'spaceBetween', align: 'center', children: ['line_text', 'line_remove'] },
    { id: 'line_text', component: 'Column', weight: 1, children: ['line_name', 'line_amount'] },
    { id: 'line_name', component: 'Text', text: { '@call': 'formatString', args: { value: '${quantity} × ${name}' } } },
    { id: 'line_amount', component: 'Text', text: money('amount'), variant: 'caption' },
    { id: 'line_remove', component: 'Button', child: 'line_remove_icon', action: { event: { name: 'remove', context: { id: { '@path': 'id' } } } },
      '@accessibility': { label: { '@call': 'formatString', args: { value: 'Remove ${name}' } } } },
    { id: 'line_remove_icon', component: 'Icon', name: 'delete' },
    { id: 'rule', component: 'Divider' },
    { id: 'total_row', component: 'Row', justify: 'spaceBetween', children: ['total_label', 'total'] },
    { id: 'total_label', component: 'Text', text: 'Total' },
    { id: 'total', component: 'Text', text: money('/total') },
    { id: 'status', component: 'Text', text: { '@path': '/status' }, variant: 'caption' },
    { id: 'actions', component: 'Row', justify: 'end', children: ['undo', 'clear', 'pay'] },
    { id: 'undo', component: 'Button', child: 'undo_label', action: { event: { name: 'undo' } } },
    { id: 'undo_label', component: 'Text', text: 'Undo' },
    { id: 'clear', component: 'Button', child: 'clear_label', action: { event: { name: 'clear' } } },
    { id: 'clear_label', component: 'Text', text: 'Clear' },
    { id: 'pay', component: 'Button', variant: 'primary', child: 'pay_label', action: { event: { name: 'pay', context: { total: { '@path': '/total' } } } },
      '@checks': [{ condition: { '@path': '/payable' }, message: 'Nothing to pay' }] },
    { id: 'pay_label', component: 'Text', text: 'Pay' },
  ];
}

export function createTill(surfaceId = 'till') {
  const cart = [];
  let removed = [];
  const total = () => Math.round(cart.reduce((sum, line) => sum + line.amount, 0) * 100) / 100;
  const update = (path, value) => ({ version: '1.0', updateDataModel: { surfaceId, path, value } });
  const cartMessages = (status) => [update('/cart', cart.map((line) => ({ ...line }))), update('/total', total()), update('/payable', cart.length > 0), update('/status', status)];
  return {
    start() {
      return [
        { version: '1.0', createSurface: { surfaceId, catalogId } },
        { version: '1.0', updateDataModel: { surfaceId, value: { products: products.map(({ id, name, price }) => ({ id, name, price })), cart: [], total: 0, payable: false, status: 'Ready' } } },
        { version: '1.0', updateComponents: { surfaceId, components: components() } },
      ];
    },
    act(action) {
      if (action.name === 'add') {
        const product = products.find((item) => item.id === action.context?.id);
        if (!product) return [update('/status', `Unknown product ${action.context?.id}`)];
        const line = cart.find((item) => item.id === product.id);
        if (line) {
          line.quantity += 1;
          line.amount = Math.round(line.quantity * product.price * 100) / 100;
        } else cart.push({ id: product.id, name: product.name, quantity: 1, amount: product.price });
        return cartMessages(`Added ${product.name}`);
      }
      if (action.name === 'remove') {
        const index = cart.findIndex((item) => item.id === action.context?.id);
        if (index < 0) return [update('/status', `Unknown line ${action.context?.id}`)];
        const line = cart[index];
        const product = products.find((item) => item.id === line.id);
        line.quantity -= 1;
        line.amount = Math.round(line.quantity * product.price * 100) / 100;
        if (line.quantity === 0) cart.splice(index, 1);
        return cartMessages(`Removed one ${line.name}`);
      }
      if (action.name === 'clear') {
        removed = cart.map((line) => ({ ...line }));
        cart.length = 0;
        return cartMessages('Cleared, Undo brings the order back');
      }
      if (action.name === 'undo') {
        if (removed.length === 0 || cart.length > 0) return [update('/status', 'Nothing to undo')];
        cart.push(...removed);
        removed = [];
        return cartMessages('Order restored');
      }
      if (action.name === 'pay') {
        if (cart.length === 0) return [update('/status', 'Nothing to pay')];
        const paid = total();
        cart.length = 0;
        return cartMessages(`Paid ${paid.toFixed(2)}`);
      }
      return [update('/status', `Unknown action ${action.name}`)];
    },
  };
}
